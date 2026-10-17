"""Private Chromium DevTools pipe transport; no listening TCP port.

The launcher must run under a dedicated unprivileged identity. This module
never disables Chromium's sandbox or certificate validation.
"""
import fcntl
import json
import os
import queue
import select
import signal
import sys
import threading
import time

MAX_MESSAGE = 8 * 1024 * 1024


class ProtocolError(RuntimeError):
    pass


class Chromium:
    def __init__(self, executable, profile, extra=()):
        if os.geteuid() == 0:
            raise ProtocolError('Chromium must run as an unprivileged user')
        if any('sandbox' in arg or 'certificate-errors' in arg or 'remote-debugging-port' in arg for arg in extra):
            raise ProtocolError('Unsafe browser argument')
        self.pid = None
        self.closed = False
        self.sequence = 0
        self.responses = queue.Queue(maxsize=64)
        self.events = queue.Queue(maxsize=128)
        self.failure = None
        # Move all pipe endpoints above reserved Chromium descriptors 3 and 4.
        endpoints = []
        for _ in range(2):
            left, right = os.pipe2(os.O_CLOEXEC)
            for fd in (left, right):
                endpoints.append(fcntl.fcntl(fd, fcntl.F_DUPFD_CLOEXEC, 10))
                os.close(fd)
        child_read, self.write_fd, self.read_fd, child_write = endpoints
        argv = [str(executable), '--headless', '--remote-debugging-pipe', '--lang=it',
                '--user-data-dir=' + str(profile), '--no-first-run', '--no-default-browser-check',
                '--disable-background-networking', '--disable-sync', '--disable-extensions',
                '--disable-component-update', '--mute-audio', '--disable-gpu',
                '--disk-cache-size=16777216', '--media-cache-size=8388608',
                '--window-size=1024,480', *extra, 'about:blank']
        actions = [(os.POSIX_SPAWN_DUP2, child_read, 3), (os.POSIX_SPAWN_DUP2, child_write, 4)]
        # Browser diagnostics must never enter the bridge's binary UI stream.
        actions.extend((os.POSIX_SPAWN_OPEN, fd, '/dev/null', os.O_WRONLY, 0) for fd in (1, 2))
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
        os.set_blocking(self.write_fd, False)
        self.reader = threading.Thread(target=self._read, daemon=True)
        self.reader.start()

    def _read(self):
        buffer = bytearray()
        try:
            while not self.closed:
                data = os.read(self.read_fd, 65536)
                if not data:
                    raise ProtocolError('Chromium pipe closed')
                buffer.extend(data)
                while 0 in buffer:
                    end = buffer.index(0)
                    if end > MAX_MESSAGE:
                        raise ProtocolError('Chromium message exceeds limit')
                    message = json.loads(buffer[:end])
                    del buffer[:end + 1]
                    if not isinstance(message, dict):
                        raise ProtocolError('Invalid Chromium message')
                    target = self.responses if 'id' in message else self.events
                    try:
                        target.put_nowait(message)
                    except queue.Full:
                        raise ProtocolError('Chromium event queue exceeds limit')
                if len(buffer) > MAX_MESSAGE:
                    raise ProtocolError('Chromium message exceeds limit')
        except (OSError, ValueError, ProtocolError) as exc:
            self.failure = exc

    def call(self, method, params=None, session=None, timeout=10):
        """Single caller only; bounded writes and reply wait, no UI thread blocking."""
        self.sequence += 1
        message = {'id': self.sequence, 'method': method, 'params': params or {}}
        if session:
            message['sessionId'] = session
        data = memoryview(json.dumps(message, ensure_ascii=True).encode() + b'\0')
        deadline = time.monotonic() + timeout
        while data:
            remaining = deadline - time.monotonic()
            if remaining <= 0 or self.closed or self.failure:
                raise ProtocolError('Chromium command unavailable or timed out')
            if select.select([], [self.write_fd], [], min(remaining, .1))[1]:
                try:
                    data = data[os.write(self.write_fd, data):]
                except BlockingIOError:
                    pass
        while time.monotonic() < deadline:
            if self.closed or self.failure:
                raise ProtocolError('Chromium stopped') from self.failure
            try:
                result = self.responses.get(timeout=.1)
            except queue.Empty:
                continue
            if result.get('id') != self.sequence:
                continue
            if 'error' in result:
                raise ProtocolError(str(result['error'].get('message', 'Chromium error')))
            return result.get('result', {})
        raise ProtocolError('Chromium command timed out')

    def close(self):
        if self.closed:
            return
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
            os.waitpid(self.pid, 0)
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
