"""Private Chromium DevTools pipe transport; no listening TCP port.

The launcher must run under a dedicated unprivileged identity. This module
never disables Chromium's sandbox or certificate validation.
"""
import fcntl
import json
import os
import queue
import re
import select
import signal
import sys
import threading
import time

MAX_MESSAGE = 8 * 1024 * 1024
APP_START_PAGE = 'data:text/html,%3Ctitle%3ERadio4G%3C/title%3E'


class ProtocolError(RuntimeError):
    pass


class ReplyTimeout(ProtocolError):
    """Fully written command, unknown outcome; never automatically replay it."""
    pass


class Chromium:
    def __init__(self, executable, profile, extra=(), wake=None, event_methods=None, wayland=False,
                 app_window=False):
        self.wake = wake
        self.event_methods = event_methods
        if os.geteuid() == 0:
            raise ProtocolError('Chromium must run as an unprivileged user')
        if any('sandbox' in arg or 'certificate-errors' in arg or 'remote-debugging-port' in arg for arg in extra):
            raise ProtocolError('Unsafe browser argument')
        self.pid = None
        self.closed = False
        self.cancel = threading.Event()
        self.sequence = 0
        self.responses = queue.Queue(maxsize=64)
        self.events = queue.Queue(maxsize=128)
        # Screencast pixels must not fill the control-event queue. Chromium
        # limits outstanding frames until ACK; retain just the newest image.
        self.frame_lock = threading.Lock()
        self.latest_frame = None
        self.frame_acks = []
        self.failure = None
        self.failure_kind = None
        self.call_phase = 'idle'
        self.last_method = 'none'
        self.last_error_code = 0
        self.diagnostics = os.environ.get('RADIO_BROWSER_TEST_DIAGNOSTICS') == '1'
        # Move all pipe endpoints above reserved Chromium descriptors 3 and 4.
        endpoints = []
        for _ in range(3 if self.diagnostics else 2):
            left, right = os.pipe2(os.O_CLOEXEC)
            for fd in (left, right):
                endpoints.append(fcntl.fcntl(fd, fcntl.F_DUPFD_CLOEXEC, 10))
                os.close(fd)
        child_read, self.write_fd, self.read_fd, child_write = endpoints[:4]
        display = '--ozone-platform=wayland' if wayland else '--headless'
        argv = [str(executable), display, '--remote-debugging-pipe', '--lang=it',
                '--user-data-dir=' + str(profile), '--no-first-run', '--no-default-browser-check',
                '--disable-background-networking', '--disable-sync', '--disable-extensions',
                '--disable-component-update',
                *(['--autoplay-policy=no-user-gesture-required'] if app_window else []),
                *(['--enable-gpu', '--use-gl=angle', '--use-angle=gles']
                  if self.diagnostics and os.environ.get('RADIO_BROWSER_GPU_PROBE') == '1'
                  else ['--disable-gpu']),
                *(['--alsa-output-device=radio', '--audio-buffer-size=1024']
                  if os.environ.get('RADIO_BROWSER_AUDIO') == '1' else ['--mute-audio']),
                '--disk-cache-size=16777216', '--media-cache-size=8388608',
                '--window-size=' + ('854,480' if app_window else '1024,480'),
                *extra, '--app=' + APP_START_PAGE if app_window else 'about:blank']
        actions = [(os.POSIX_SPAWN_DUP2, child_read, 3), (os.POSIX_SPAWN_DUP2, child_write, 4)]
        # Browser diagnostics must never enter the bridge's binary UI stream.
        actions.extend((os.POSIX_SPAWN_OPEN, fd, '/dev/null', os.O_WRONLY, 0) for fd in (1, 2))
        if self.diagnostics:
            actions.append((os.POSIX_SPAWN_DUP2, endpoints[5], 2))
        actions.extend((os.POSIX_SPAWN_CLOSE, fd) for fd in endpoints)
        try:
            # The tiny exec trampoline arms PDEATHSIG before Chromium starts.
            # No preexec_fn runs in this multithreaded Python process.
            child = [sys.executable, os.path.abspath(__file__), str(os.getpid()), *argv]
            self.pid = os.posix_spawn(sys.executable, child, os.environ.copy(), file_actions=actions, setsid=True)
        except BaseException:
            for fd in endpoints:
                os.close(fd)
            raise
        os.close(child_read)
        os.close(child_write)
        if self.diagnostics:
            os.close(endpoints[5])
            threading.Thread(target=self._fatal_site, args=(endpoints[4],), daemon=True).start()
        os.set_blocking(self.write_fd, False)
        self.reader = threading.Thread(target=self._read, daemon=True)
        self.reader.start()

    @staticmethod
    def _fatal_site(fd):
        # Only report Chromium source basenames and line numbers. Messages
        # and assertions may contain URLs, so never copy the offending line.
        with os.fdopen(fd, 'rb') as stream:
            reported = 0
            while line := stream.readline(8192):
                match = re.search(rb':FATAL:(?:[a-zA-Z0-9_./-]+/)?([\w-]+\.(?:cc|cpp|c|h)):(\d{1,7})\]', line)
                if match and reported < 8:
                    print('BROWSER_FATAL_SITE ' + b':'.join(match.groups()).decode('ascii'),
                          file=sys.stderr, flush=True)
                    assertion = re.search(rb'Check failed: ([!A-Za-z_][A-Za-z0-9_:().!<>= &*\[\]-]{0,180})\.', line)
                    if assertion:
                        print('BROWSER_FATAL_CHECK ' + assertion.group(1).decode('ascii'),
                              file=sys.stderr, flush=True)
                    if match.group(1) == b'service_worker_registration.cc':
                        reason = line[match.end():].strip()
                        reason = re.sub(rb'https?://\S+|[\w.+-]+@[\w.-]+', b'<redacted>', reason)
                        print('BROWSER_FATAL_REASON ' + reason[:240].decode('ascii', 'replace'),
                              file=sys.stderr, flush=True)
                    reported += 1

    def _read(self):
        buffer = bytearray()
        try:
            while not self.closed:
                data = os.read(self.read_fd, 65536)
                if not data:
                    self.failure_kind = 'pipe_eof'
                    raise ProtocolError('Chromium pipe closed')
                buffer.extend(data)
                while 0 in buffer:
                    end = buffer.index(0)
                    if end > MAX_MESSAGE:
                        self.failure_kind = 'message_limit'
                        raise ProtocolError('Chromium message exceeds limit')
                    message = json.loads(buffer[:end])
                    del buffer[:end + 1]
                    if not isinstance(message, dict):
                        self.failure_kind = 'invalid_message'
                        raise ProtocolError('Invalid Chromium message')
                    method = message.get('method', '')
                    if method.startswith('Media.') or method.startswith('Network.'):
                        # Consume high-volume diagnostics here, not the control
                        # queue. Never emit URLs, headers, ids or free text.
                        if self.diagnostics and method == 'Media.playerPropertiesChanged':
                            allowed = {'kVideoDecoderName', 'kAudioDecoderName', 'kVideoTracks', 'kAudioTracks'}
                            decoders = ('FFmpegVideoDecoder', 'VpxVideoDecoder', 'Dav1dVideoDecoder',
                                        'FFmpegAudioDecoder', 'OpusAudioDecoder', 'MojoVideoDecoder',
                                        'V4L2VideoDecoder', 'VideoDecoderPipeline')
                            for prop in message.get('params', {}).get('properties', []):
                                if prop.get('name') == 'kIsPlatformVideoDecoder':
                                    value = prop.get('value')
                                    if value in ('true', 'false'):
                                        print('BROWSER_DECODER platform=' + value, file=sys.stderr, flush=True)
                                if prop.get('name') in allowed:
                                    value = prop.get('value', '')
                                    labels = [x for x in decoders + ('vp8', 'vp9', 'av1', 'h264', 'opus', 'aac')
                                              if x in value]
                                    if labels:
                                        print('BROWSER_DECODER ' + ' '.join(labels), file=sys.stderr, flush=True)
                        elif self.diagnostics and method == 'Network.loadingFailed':
                            error = message.get('params', {}).get('errorText', '')
                            category = ('tls' if error.startswith('net::ERR_CERT_') or error.startswith('net::ERR_SSL_')
                                        else 'dns' if error == 'net::ERR_NAME_NOT_RESOLVED'
                                        else 'cancelled' if message.get('params', {}).get('canceled') else 'other')
                            print('BROWSER_NETWORK failure=' + category, file=sys.stderr, flush=True)
                        elif self.diagnostics and method == 'Media.playerErrorsRaised':
                            print('BROWSER_MEDIA_ERROR present=1', file=sys.stderr, flush=True)
                        continue
                    if message.get('method') == 'Page.screencastFrame':
                        with self.frame_lock:
                            self.latest_frame = message
                            self.frame_acks.append((message.get('sessionId'),
                                message.get('params', {}).get('sessionId')))
                            if len(self.frame_acks) > 16:
                                self.failure_kind = 'frame_ack_limit'
                                raise ProtocolError('Too many outstanding frames')
                        if self.wake is not None:
                            self.wake.set()
                        continue
                    if 'id' not in message and self.event_methods is not None and method not in self.event_methods:
                        continue
                    target = self.responses if 'id' in message else self.events
                    try:
                        target.put_nowait(message)
                        if target is self.events and self.wake is not None:
                            self.wake.set()
                    except queue.Full:
                        self.failure_kind = 'response_queue_full' if 'id' in message else 'event_queue_full'
                        raise ProtocolError('Chromium event queue exceeds limit')
                if len(buffer) > MAX_MESSAGE:
                    self.failure_kind = 'message_limit'
                    raise ProtocolError('Chromium message exceeds limit')
        except (OSError, ValueError, ProtocolError) as exc:
            if self.failure_kind is None:
                self.failure_kind = 'transport_or_protocol'
            self.failure = exc

    def take_frame(self):
        with self.frame_lock:
            frame, acknowledgements = self.latest_frame, self.frame_acks
            self.latest_frame, self.frame_acks = None, []
        return frame, acknowledgements

    def call(self, method, params=None, session=None, timeout=10):
        started = time.monotonic()
        # Store only a fixed vocabulary, never caller/page strings.
        self.last_method = method if method in ('Runtime.evaluate', 'Page.navigate',
            'Page.startScreencast', 'Page.stopScreencast', 'Page.screencastFrameAck',
            'Emulation.setDeviceMetricsOverride', 'Input.dispatchMouseEvent',
            'Input.dispatchTouchEvent', 'Browser.getVersion') else 'other'
        self.last_error_code = 0
        outcome = 'ok'
        try:
            return self._call(method, params, session, timeout)
        except ProtocolError:
            outcome = self.failure_kind or ('timeout' if time.monotonic() - started >= timeout else 'protocol_error')
            raise
        finally:
            if self.diagnostics:
                # A fixed vocabulary prevents caller/page strings entering logs.
                name = method if method in ('Page.captureScreenshot', 'Page.navigate',
                    'Runtime.evaluate', 'Input.dispatchTouchEvent', 'Input.insertText',
                    'Input.dispatchKeyEvent', 'Browser.getVersion', 'Page.stopLoading',
                    'Target.getTargets', 'Target.createTarget', 'Target.attachToTarget', 'Target.closeTarget',
                    'Target.setDiscoverTargets', 'Browser.setDownloadBehavior', 'Browser.setPermission',
                    'Page.enable', 'Inspector.enable', 'Page.getFrameTree',
                    'Page.setInterceptFileChooserDialog', 'Emulation.setDeviceMetricsOverride',
                    'Emulation.setTouchEmulationEnabled', 'Page.setDocumentContent',
                    'Page.startScreencast', 'Page.stopScreencast', 'Page.addScriptToEvaluateOnNewDocument',
                    'Page.screencastFrameAck', 'Page.reload',
                    'Page.getNavigationHistory', 'Page.navigateToHistoryEntry',
                    'Input.dispatchMouseEvent', 'Page.handleJavaScriptDialog') else 'other'
                print('BROWSER_CDP method=%s elapsed_ms=%d outcome=%s phase=%s scope=%s' %
                      (name, (time.monotonic() - started) * 1000, outcome, self.call_phase,
                       'renderer' if session else 'browser'), file=sys.stderr, flush=True)

    def _call(self, method, params=None, session=None, timeout=10):
        """Single caller only; bounded writes and reply wait, no UI thread blocking."""
        self.sequence += 1
        message = {'id': self.sequence, 'method': method, 'params': params or {}}
        if session:
            message['sessionId'] = session
        data = memoryview(json.dumps(message, ensure_ascii=True).encode() + b'\0')
        deadline = time.monotonic() + timeout
        self.call_phase = 'write'
        while data:
            remaining = deadline - time.monotonic()
            if remaining <= 0 or self.closed or self.failure or self.cancel.is_set():
                raise ProtocolError('Chromium command unavailable or timed out')
            if select.select([], [self.write_fd], [], min(remaining, .1))[1]:
                try:
                    data = data[os.write(self.write_fd, data):]
                except BlockingIOError:
                    pass
        self.call_phase = 'reply'
        while time.monotonic() < deadline:
            if self.closed or self.failure or self.cancel.is_set():
                raise ProtocolError('Chromium stopped') from self.failure
            try:
                result = self.responses.get(timeout=.1)
            except queue.Empty:
                continue
            if result.get('id') != self.sequence:
                continue
            if 'error' in result:
                code = result['error'].get('code', 0)
                self.last_error_code = code if type(code) is int else 0
                raise ProtocolError(str(result['error'].get('message', 'Chromium error')))
            return result.get('result', {})
        raise ReplyTimeout('Chromium command timed out')

    def exit_status(self):
        """Observe without reaping: keep the PID reserved until group cleanup."""
        result = os.waitid(os.P_PID, self.pid, os.WEXITED | os.WNOHANG | os.WNOWAIT)
        if result is None:
            return None
        return {'code': result.si_code, 'status': result.si_status}

    def close(self):
        if self.closed:
            return
        if self.diagnostics:
            status = self.exit_status()
            # Numeric wait status only; never print argv, CDP payloads or errors.
            print('BROWSER_EXIT_BEFORE_CLEANUP ' + json.dumps({'exit': status,
                  'namespace_pid': self.pid, 'transport': self.failure_kind}), file=sys.stderr, flush=True)
        self.closed = True
        # Kill the owned process group even when the browser parent has died.
        # Target launcher additionally owns the complete session in a cgroup.
        for sig in (signal.SIGTERM, signal.SIGKILL):
            try:
                os.killpg(self.pid, sig)
            except ProcessLookupError:
                break
            if sig == signal.SIGTERM:
                time.sleep(.2)
        try:
            _, status = os.waitpid(self.pid, 0)
            if self.diagnostics:
                print('BROWSER_EXIT_AFTER_CLEANUP status=' + str(status), file=sys.stderr, flush=True)
        except ChildProcessError:
            pass
        os.close(self.write_fd)
        self.reader.join(timeout=1)
        os.close(self.read_fd)

    def __enter__(self):
        return self

    def __exit__(self, *args):
        self.close()


if __name__ == '__main__':
    import ctypes
    if len(sys.argv) < 3:
        sys.exit(125)
    expected_parent = int(sys.argv[1])
    libc = ctypes.CDLL(None, use_errno=True)
    if libc.prctl(1, signal.SIGKILL, 0, 0, 0) != 0 or os.getppid() != expected_parent:
        sys.exit(125)
    os.execv(sys.argv[2], sys.argv[2:])
