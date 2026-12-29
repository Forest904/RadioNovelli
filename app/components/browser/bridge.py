#!/usr/bin/env python3
"""Chromium worker for LVGL. Binary stdout; bounded JSON commands on stdin.

Packet: one type byte, four little-endian length bytes, then payload.
S=status UTF-8, F=JPEG (legacy PNG accepted by UI), U=current URL. No page data is written to logs.
This worker has no access to framebuffer, touch, audio hardware or application storage.
"""
import argparse
import base64
import json
import math
import os
from pathlib import Path
import queue
import re
import select
import shutil
import struct
import sys
import tempfile
import threading
import time
from cdp import Chromium, ProtocolError, ReplyTimeout
import cdp
from url import navigation

MAX_FRAME = 4 * 1024 * 1024

# Temporary ARM compatibility workaround. The browser process aborts in
# service_worker_registration.cc on the YouTube consent-to-home transition.
# Keep normal network navigation and leave registration on other sites alone.
YOUTUBE_WORKER_GUARD = '''(() => {
    if (!['youtube.com','www.youtube.com','m.youtube.com','consent.youtube.com']
            .includes(location.hostname) || !navigator.serviceWorker) return;
    Object.defineProperty(navigator.serviceWorker, 'register', {
        configurable: true, value: () => Promise.reject(
            new DOMException('Service worker unavailable', 'NotSupportedError'))
    });
})();'''

# Native scrollbars reflect document height/position without periodic JS probes.
# Isolated world prevents page scripts from replacing our DOM helpers.
SCROLLBAR_SCRIPT = '''(() => {
const install=()=>{if(document.getElementById('radio4g-scrollbar-style'))return;
const s=document.createElement('style');s.id='radio4g-scrollbar-style';
s.textContent=`html{scrollbar-gutter:stable!important;overflow-y:scroll!important}
*{scrollbar-width:auto!important;scrollbar-color:auto!important}
*::-webkit-scrollbar{width:48px!important}
*::-webkit-scrollbar-track{background:#faf6ef!important}
*::-webkit-scrollbar-thumb{background:#805334!important;border:10px solid #faf6ef!important;border-radius:24px!important;min-height:48px!important}
*::-webkit-scrollbar-button{display:none!important}`;
(document.head||document.documentElement).appendChild(s);};
if(document.documentElement)install();
document.addEventListener('DOMContentLoaded',install,{once:true});})();'''


class FramePacer:
    """Bound production by measured consumer latency, never queue old frames."""
    def __init__(self, baseline=False, interval=.05):
        self.baseline = baseline
        self.floor = .2 if baseline else interval
        self.interval = self.floor

    def consumed(self, seconds):
        if not self.baseline:
            target = max(self.floor, min(.5, seconds * 1.25))
            # Back off promptly; recover gradually to avoid oscillation.
            self.interval = target if target > self.interval else .8*self.interval + .2*target


def codec_metrics(browser, session):
    # Capability claims are not playback evidence. No page strings are logged.
    expression = '''(() => {const types={vp8:'video/webm; codecs="vp8"',
    vp9:'video/webm; codecs="vp09.00.10.08"',av1:'video/mp4; codecs="av01.0.00M.08"',
    h264:'video/mp4; codecs="avc1.42E01E"',opus:'audio/webm; codecs="opus"',
    aac:'audio/mp4; codecs="mp4a.40.2"'};const r={};
    for(const [k,v] of Object.entries(types))r[k]=+MediaSource.isTypeSupported(v);return r;})()'''
    result = browser.call('Runtime.evaluate', {'expression': expression, 'returnByValue': True},
                          session=session, timeout=2).get('result', {}).get('value', {})
    values = {k: result[k] for k in ('vp8', 'vp9', 'av1', 'h264', 'opus', 'aac')
              if isinstance(result, dict) and type(result.get(k)) is int and result[k] in (0, 1)}
    print('BROWSER_CODECS ' + json.dumps(values, sort_keys=True), file=sys.stderr, flush=True)


def jpeg_dimensions(data):
    if data[:2] != b'\xff\xd8':
        raise ProtocolError('Invalid JPEG')
    at = 2
    while at < len(data):
        if data[at] != 255:
            break
        while at < len(data) and data[at] == 255:
            at += 1
        if at+3 > len(data):
            break
        marker = data[at]
        at += 1
        length = int.from_bytes(data[at:at+2], 'big')
        if length < 2 or at+length > len(data) or marker in (0, 216, 217, 218):
            break
        if marker == 192:
            if length != 17 or data[at+2] != 8 or data[at+7] != 3:
                break
            height, width = struct.unpack('>HH', data[at+3:at+7])
            return width, height
        at += length
    raise ProtocolError('Invalid JPEG dimensions')


def loading_metrics(browser, session):
    """Numeric Navigation Timing only: never return URLs or page contents."""
    expression = '''(() => {const n=performance.getEntriesByType('navigation')[0];
    if(!n)return {};return {dns_ms:n.domainLookupEnd-n.domainLookupStart,
    connect_ms:n.connectEnd-n.connectStart,
    tls_ms:n.secureConnectionStart>0?n.connectEnd-n.secureConnectionStart:0,
    ttfb_ms:n.responseStart-n.requestStart,
    download_ms:n.responseEnd-n.responseStart,
    dom_ms:n.domInteractive-n.responseEnd,
    load_ms:n.loadEventStart,bytes:n.transferSize};})()'''
    try:
        value = browser.call('Runtime.evaluate', {'expression': expression,
            'returnByValue': True}, session=session, timeout=2).get('result', {}).get('value', {})
        names = ('dns_ms', 'connect_ms', 'tls_ms', 'ttfb_ms', 'download_ms', 'dom_ms', 'load_ms', 'bytes')
        metrics = {key: round(value[key], 2) for key in names
                   if isinstance(value, dict) and type(value.get(key)) in (int, float)
                   and math.isfinite(value[key]) and value[key] >= 0}
        print('BROWSER_LOAD ' + json.dumps(metrics, sort_keys=True), file=sys.stderr, flush=True)
    except ProtocolError:
        pass
WELCOME = '''<!doctype html><html lang="it"><meta charset="utf-8">
<title>Browser Radio4G</title><style>
body{margin:48px;font:24px sans-serif;background:#f7faf8;color:#25322b}
h1{font-size:36px}p{max-width:850px;line-height:1.5}
html{overflow-y:scroll;scrollbar-gutter:stable}
::-webkit-scrollbar{width:48px}
::-webkit-scrollbar-track{background:#faf6ef}
::-webkit-scrollbar-thumb{background:#805334;border:10px solid #faf6ef;border-radius:24px;min-height:48px}
a{display:inline-block;padding:14px 24px;background:#805334;color:white;border-radius:10px}
</style><h1>Internet sulla radio</h1>
<a href="https://www.youtube.com/">Apri YouTube</a>
<p>Scrivi un indirizzo o una ricerca nella barra in alto e premi Vai.</p>
<p>Per scrivere in una pagina, tocca il campo e poi Tastiera.
Trascina la barra a destra per scorrere.</p>
<p>Back chiude il browser e torna alle Impostazioni.
I dati di navigazione vengono cancellati alla chiusura.</p></html>'''


class YoutubePage:
    """Control the trusted top-level page. Iframe events cannot issue commands."""
    states = dict(ready=2, blocked=3, playing=4, paused=5, buffering=6, ended=7, error=8)
    events = {'Page.domContentEventFired', 'Runtime.executionContextCreated',
              'Runtime.executionContextsCleared', 'Runtime.bindingCalled'}

    def __init__(self, url, main_frame, call, send, cast, capture):
        self.url = url
        self.main_frame = main_frame
        self.call = call
        self.send = send
        self.cast = cast
        self.capture = capture
        self.context = None
        self.ready = False
        self.attempt = 0
        self.capture_since = 0
        self.deadline = 0
        self.document_event = False
        self.next_document_check = 0

    def start(self):
        print('BROWSER_YOUTUBE_RUNTIME_ENABLE', file=sys.stderr, flush=True)
        self.call('Runtime.enable')
        self.call('Runtime.addBinding', {'name': 'radioYoutubeEvent'})
        print('BROWSER_YOUTUBE_NAVIGATE', file=sys.stderr, flush=True)
        self.deadline = time.monotonic() + 20
        try:
            error = self.call('Page.navigate', {'url': self.url}).get('errorText')
        except ReplyTimeout:
            print('BROWSER_YOUTUBE_NAVIGATION_PENDING', file=sys.stderr, flush=True)
            return
        if error:
            category = 1 if error.startswith(('net::ERR_CERT_', 'net::ERR_SSL_')) else (
                2 if error == 'net::ERR_NAME_NOT_RESOLVED' else 3)
            print('BROWSER_YOUTUBE_NAVIGATION_FAILED reason_code=%d' % category, file=sys.stderr, flush=True)
            raise ProtocolError('YouTube page unavailable')
        print('BROWSER_YOUTUBE_NAVIGATION_ACCEPTED', file=sys.stderr, flush=True)

    def evaluate(self, expression):
        source = f'location.href === {json.dumps(self.url)} && ({expression})'
        return self.call('Runtime.evaluate', {'expression': source, 'returnByValue': True}
                         ).get('result', {}).get('value')

    def state(self, code):
        self.send(b'M', struct.pack('<BI', code, self.attempt))

    def health(self):
        if self.ready:
            return
        now = time.monotonic()
        if now >= self.deadline:
            print('BROWSER_YOUTUBE_DOCUMENT_TIMEOUT', file=sys.stderr, flush=True)
            raise ProtocolError('YouTube page unavailable')
        if self.document_event and now >= self.next_document_check:
            self.next_document_check = now + .25
            try:
                ready = self.evaluate('typeof window.radioYoutubePage?.show === "function"')
            except ReplyTimeout:
                return
            if ready and time.monotonic() < self.deadline:
                self.ready = True
                print('BROWSER_YOUTUBE_DOCUMENT_READY', file=sys.stderr, flush=True)
                self.send(b'R', b'1')

    def event(self, method, params):
        if method == 'Runtime.executionContextsCleared':
            self.context = None
        elif method == 'Runtime.executionContextCreated':
            context = params['context']
            auxiliary = context.get('auxData', {})
            if auxiliary.get('isDefault') and auxiliary.get('frameId') == self.main_frame:
                self.context = context['id']
        elif method == 'Page.frameNavigated':
            frame = params.get('frame', {})
            if not frame.get('parentId'):
                if frame.get('unreachableUrl') == self.url or (self.ready and frame.get('url') != self.url):
                    raise ProtocolError('YouTube page unavailable')
                if frame.get('url') == self.url:
                    self.document_event = True
        elif method == 'Page.domContentEventFired' and not self.ready:
            self.document_event = True
        elif method == 'Runtime.bindingCalled' and self.attempt and self.context is not None:
            self.player_event(params)

    def player_event(self, params):
        payload = params.get('payload', '')
        if (params.get('name') != 'radioYoutubeEvent' or
                params.get('executionContextId') != self.context or len(payload) > 80):
            return
        try:
            values = json.loads(payload)
        except ValueError:
            return
        if (isinstance(values, list) and len(values) == 2 and
                type(values[0]) is int and values[0] == self.attempt and
                isinstance(values[1], str) and values[1] in self.states):
            self.state(self.states[values[1]])
        elif (isinstance(values, list) and len(values) in (3, 5) and
              type(values[0]) is int and values[0] == self.attempt):
            if len(values) == 3 and values[1] == 'error_code' and type(values[2]) is int and 0 <= values[2] <= 65535:
                self.telemetry(1, values[2], 0, 0)
            elif (len(values) == 5 and values[1] == 'media' and
                  all(type(value) is int and 0 <= value <= 0xffffffff for value in values[2:]) and
                  values[4] <= 1000):
                self.telemetry(2, *values[2:])

    def telemetry(self, kind, first, second, third):
        self.send(b'G', struct.pack('<BIIII', kind, self.attempt, first, second, third))

    def show(self, command):
        video, attempt = command.get('video'), command.get('attempt')
        if (not self.ready or self.attempt or not isinstance(video, str) or
                not re.fullmatch(r'[A-Za-z0-9_-]{11}', video) or
                type(attempt) is not int or not 1 <= attempt <= 0xffffffff):
            return
        self.attempt = attempt
        if not self.evaluate(f'window.radioYoutubePage.show({json.dumps(video)}, {attempt}, true)'):
            raise ProtocolError('YouTube page unavailable')
        self.state(1)
        self.capture_since = time.time()
        if self.capture:
            self.call('Page.startScreencast', self.cast)

    def clear(self):
        if not self.attempt:
            return
        self.attempt = 0
        if not self.evaluate('window.radioYoutubePage.clear()'):
            raise ProtocolError('YouTube page unavailable')
        if self.capture:
            self.call('Page.stopScreencast')
        self.state(0)

    def accept_frame(self, params):
        # A late compositor frame from a previous screencast must be ACKed
        # but cannot appear in the next playback attempt.
        timestamp = params.get('metadata', {}).get('timestamp', 0)
        return self.attempt and timestamp >= self.capture_since

def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--executable', required=True)
    parser.add_argument('--runtime', required=True, type=Path)
    parser.add_argument('--youtube-page', default=getattr(cdp, 'YOUTUBE_PAGE', None))
    display = parser.add_mutually_exclusive_group()
    display.add_argument('--youtube-wayland-probe', action='store_true',
                         help='Use a nested Wayland compositor with the local YouTube fixture')
    display.add_argument('--youtube-wayland', action='store_true',
                         help='Present directly on the session compositor')
    captures = ('1024x480', '854x480', '640x360')
    parser.add_argument('--youtube-capture', choices=captures, default=getattr(
        cdp, 'YOUTUBE_CAPTURE', os.environ.get('RADIO_YOUTUBE_CAPTURE', '854x480')))
    parser.add_argument('--youtube-frame-ms', type=int,
                        default=getattr(cdp, 'YOUTUBE_FRAME_MS', int(os.environ.get('RADIO_YOUTUBE_FRAME_MS', '50'))))
    args = parser.parse_args()
    if args.youtube_page and (args.youtube_capture not in captures or not 33 <= args.youtube_frame_ms <= 200):
        parser.error('Invalid YouTube capture size or frame interval')
    wayland = args.youtube_wayland or args.youtube_wayland_probe
    if wayland and (not args.youtube_page or not os.environ.get('WAYLAND_DISPLAY')):
        parser.error('Wayland requires a YouTube page URL and a compositor socket')
    geometry = '854x480' if args.youtube_wayland else args.youtube_capture
    width, initial_height = map(int, geometry.split('x')) if args.youtube_page else (1024, 480)
    commands = queue.Queue(maxsize=32)
    wake = threading.Event()
    pending_scrollbar = [None]
    scrollbar_lock = threading.Lock()
    stop = threading.Event()
    graceful_stop = threading.Event()
    os.set_blocking(1, False)

    def send(kind, data):
        if isinstance(data, str):
            data = data.encode('utf-8')
        if len(data) > MAX_FRAME:
            raise ProtocolError('Frame exceeds limit')
        packet = memoryview(kind + struct.pack('<I', len(data)) + data)
        deadline = time.monotonic() + 3
        while packet:
            if stop.is_set() or time.monotonic() >= deadline:
                raise ProtocolError('UI unavailable')
            if select.select([], [1], [], .1)[1]:
                try:
                    packet = packet[os.write(1, packet):]
                except BlockingIOError:
                    pass

    def read_commands():
        pending = bytearray()
        try:
            while not stop.is_set():
                if not select.select([0], [], [], .1)[0]:
                    continue
                chunk = os.read(0, 4096)
                if not chunk:
                    graceful_stop.set()
                    break
                pending.extend(chunk)
                while b'\n' in pending:
                    end = pending.index(b'\n')
                    if end > 16383:
                        return
                    command = json.loads(pending[:end])
                    del pending[:end + 1]
                    if not isinstance(command, dict):
                        return
                    if command.get('command') == 'close':
                        graceful_stop.set()
                        return
                    if command.get('command') == 'scrollbar':
                        with scrollbar_lock:
                            if command.get('phase') == 'move':
                                pending_scrollbar[0] = command
                                wake.set()
                                continue
                            pending_scrollbar[0] = None
                    commands.put_nowait(command)
                    wake.set()
                if len(pending) > 16384:
                    break
        except (ValueError, OSError, queue.Full):
            pass
        finally:
            stop.set()
            wake.set()
            if browser:
                browser.cancel.set()

    args.runtime.mkdir(mode=0o700, parents=True, exist_ok=True)
    session_dir = Path(tempfile.mkdtemp(prefix='session-', dir=args.runtime))
    browser = None
    player = None
    if args.youtube_page and 'RADIO_BROWSER_PLAYER_FD' in os.environ:
        os.close(int(os.environ.pop('RADIO_BROWSER_PLAYER_FD')))
    if 'RADIO_BROWSER_PLAYER_FD' in os.environ:
        from video_player import PlayerConnection, watch_url
        player = PlayerConnection(int(os.environ['RADIO_BROWSER_PLAYER_FD']))
    phase = 'startup'
    command_reader = threading.Thread(target=read_commands)
    command_reader.start()
    try:
        send(b'S', 'Avvio browser...')
        event_methods = {
            'Page.loadEventFired', 'Page.frameStartedLoading', 'Page.frameNavigated',
            'Page.navigatedWithinDocument', 'Page.javascriptDialogOpening',
            'Inspector.targetCrashed', 'Target.targetCreated', 'Page.fileChooserOpened'}
        if args.youtube_page:
            event_methods |= YoutubePage.events
        browser = Chromium(args.executable, session_dir, wake=wake, event_methods=event_methods,
                           wayland=wayland, app_window=args.youtube_wayland)
        if stop.is_set():
            browser.cancel.set()
        # A cold ARM Wayland launch took 64 s before the first DevTools reply.
        # Chromium can turn --app=about:blank into a new-tab window.
        # Keep the original app window on the single-toplevel Weston shell.
        initial_url = cdp.APP_START_PAGE if args.youtube_wayland else 'about:blank'
        startup_timeout = 90 if args.youtube_wayland else 30
        pages = browser.call('Target.getTargets', timeout=startup_timeout)['targetInfos']
        target = next((page['targetId'] for page in pages
                       if page.get('type') == 'page' and page.get('url') == initial_url), None)
        if target is None:
            target = browser.call('Target.createTarget', {'url': 'about:blank'}, timeout=startup_timeout)['targetId']
        session = browser.call('Target.attachToTarget', {'targetId': target, 'flatten': True})['sessionId']

        interactive = False

        def call(method, params=None):
            timeout = 2 if interactive else 30
            if args.youtube_wayland and method in ('Page.navigate', 'Runtime.evaluate'):
                timeout = 10
            return browser.call(method, params, session=session, timeout=timeout)

        browser.call('Browser.setDownloadBehavior', {'behavior': 'deny'}, timeout=30)
        for permission in ('geolocation', 'notifications', 'microphone', 'camera',
                           'clipboard-read', 'clipboard-write', 'midi'):
            print('BROWSER_PERMISSION phase=begin name=' + permission, file=sys.stderr, flush=True)
            browser.call('Browser.setPermission',
                         {'permission': {'name': permission}, 'setting': 'denied'}, timeout=30)
            print('BROWSER_PERMISSION phase=complete name=' + permission, file=sys.stderr, flush=True)
        browser.call('Target.setDiscoverTargets', {'discover': True}, timeout=30)
        call('Page.enable')
        call('Page.addScriptToEvaluateOnNewDocument', {'source': YOUTUBE_WORKER_GUARD})
        call('Inspector.enable')
        if not args.youtube_page:
            call('Page.addScriptToEvaluateOnNewDocument', {'source': SCROLLBAR_SCRIPT,
                 'worldName': 'radio4g-scrollbar'})
        main_frame = call('Page.getFrameTree')['frameTree']['frame']['id']
        call('Page.setInterceptFileChooserDialog', {'enabled': True})
        call('Emulation.setDeviceMetricsOverride', {'width': width, 'height': initial_height,
                                                   'deviceScaleFactor': 1, 'mobile': False})
        call('Emulation.setTouchEmulationEnabled', {'enabled': True, 'maxTouchPoints': 1})
        if not args.youtube_page:
            call('Page.setDocumentContent', {'frameId': main_frame, 'html': WELCOME})
            call('Runtime.evaluate', {'expression': SCROLLBAR_SCRIPT})
            send(b'S', 'Inserisci un indirizzo o una ricerca')
        interactive = True
        baseline = os.environ.get('RADIO_BROWSER_FRAME_PROFILE') == 'baseline'
        pacer = FramePacer(baseline, args.youtube_frame_ms / 1000 if args.youtube_page else .05)
        quality = 75 if baseline else 65
        if os.environ.get('RADIO_BROWSER_TEST_DIAGNOSTICS') == '1':
            try:
                gpu = browser.call('SystemInfo.getInfo', timeout=3).get('gpu', {})
                renderer = gpu.get('auxAttributes', {}).get('glRenderer', '')
                print('BROWSER_RENDERER ' + json.dumps({'renderer': renderer[:200],
                    'compositing': gpu.get('featureStatus', {}).get('gpu_compositing')}),
                    file=sys.stderr, flush=True)
            except ProtocolError:
                pass
            try:
                call('Media.enable')
                call('Network.enable', {'maxTotalBufferSize': 0, 'maxResourceBufferSize': 0})
                codec_metrics(browser, session)
            except ProtocolError:
                pass
        next_frame = 0
        viewport_height = initial_height
        desired_height = initial_height
        loading_since = None
        page_failed = False
        awaiting_ui = False
        frame_sent_at = 0
        next_health = time.monotonic() + 10
        health_failed = False
        slow_notice = False
        scrollbar_down = False
        cast = {'format': 'jpeg', 'quality': quality, 'maxWidth': width, 'maxHeight': initial_height,
                'everyNthFrame': 1}
        youtube = None
        pending_frame = None
        discarded = 0
        capture = not wayland and os.environ.get('RADIO_BROWSER_PROBE_MODE') != 'pipe'
        if args.youtube_page:
            youtube = YoutubePage(args.youtube_page, main_frame, call, send, cast, capture)
            youtube.start()
        elif capture:
            browser.call('Page.startScreencast', cast, session=session, timeout=30)
        while not stop.is_set():
            wake.clear()
            if player and player.active:
                result = player.poll()
                if result is not None:
                    player.active = False
                    send(b'V', b'0')
                    send(b'S', 'Pronto' if result == 0 else 'Riproduzione video non riuscita.')
            phase = 'health'
            if browser.failure:
                raise ProtocolError('Browser terminato')
            if youtube:
                youtube.health()
            if not youtube and not (player and player.active) and not health_failed and os.environ.get('RADIO_BROWSER_TEST_DIAGNOSTICS') == '1' and time.monotonic() >= next_health:
                # Missing frames may simply mean a static page. Separate
                # browser-pipe health from renderer execution without reading
                # page data; bounded probes run only in the diagnostic build.
                for method, params, scope in (('Browser.getVersion', {}, None),
                        ('Runtime.evaluate', {'expression': '1'}, session)):
                    try:
                        browser.call(method, params, session=scope, timeout=2)
                    except ProtocolError:
                        health_failed = True
                # A timed-out renderer must not be burdened with repeated JS
                # probes. The browser-scope reply above remains a separate gate.
                if health_failed:
                    next_health = float('inf')
                try:
                    if health_failed:
                        raise ProtocolError('Diagnostic probes suspended')
                    result=browser.call('Runtime.evaluate', {'expression': '''(() => {
                    const v=document.querySelector('video');if(!v)return {};
                    const q=v.getVideoPlaybackQuality();return {time:v.currentTime,paused:+v.paused,
                    ready:v.readyState,network:v.networkState,error:v.error?v.error.code:0,
                    width:v.videoWidth,height:v.videoHeight,frames:q.totalVideoFrames,dropped:q.droppedVideoFrames,
                    buffer:v.buffered.length?Math.max(0,v.buffered.end(v.buffered.length-1)-v.currentTime):0,
                    ended:+v.ended,rate:v.playbackRate};})()''',
                        'returnByValue':True},session=session,timeout=2).get('result',{}).get('value',{})
                    values={k:round(result[k],3) for k in ('time','paused','ready','network','error','width','height','frames','dropped','buffer','ended','rate')
                        if isinstance(result,dict) and type(result.get(k)) in (int,float) and math.isfinite(result[k])}
                    print('BROWSER_MEDIA '+json.dumps(values,sort_keys=True),file=sys.stderr,flush=True)
                except ProtocolError:
                    pass
                next_health = time.monotonic() + 10
            try:
                command = commands.get_nowait()
            except queue.Empty:
                with scrollbar_lock:
                    command = pending_scrollbar[0] or {}
                    pending_scrollbar[0] = None
            action = command.get('command')
            if action in ('navigate', 'touch', 'scroll', 'scrollbar', 'key') and not awaiting_ui:
                next_frame = 0
            phase = 'command'
            try:
                if player and player.active and action and action != 'frame_ready':
                    if action in ('video_back', 'previous', 'touch'):
                        player.close()
                    continue
                if youtube and action == 'youtube_play':
                    youtube.show(command)
                    pending_frame = None
                    next_frame = 0
                elif youtube and action == 'youtube_clear':
                    youtube.clear()
                    pending_frame = None
                elif youtube and action not in ('frame_ready', 'touch'):
                    pass
                elif action == 'frame_ready':
                    if awaiting_ui:
                        pacer.consumed(time.monotonic() - frame_sent_at)
                        next_frame = frame_sent_at + pacer.interval
                    awaiting_ui = False
                    if os.environ.get('RADIO_BROWSER_TEST_DIAGNOSTICS') == '1':
                        print('BROWSER_PRESENT elapsed_ms=%d' % ((time.monotonic() - frame_sent_at) * 1000), file=sys.stderr, flush=True)
                elif action == 'navigate':
                    try:
                        url = navigation(command.get('text', ''))
                        page_failed = False
                        slow_notice = False
                        loading_since = time.monotonic()
                        send(b'S', 'Caricamento...')
                        result = call('Page.navigate', {'url': url})
                        if result.get('errorText'):
                            page_failed = True
                            send(b'S', 'Pagina non raggiungibile: ' + result['errorText'][:100])
                        else:
                            loading_since = time.monotonic()
                    except ValueError as exc:
                        send(b'S', str(exc))
                elif action == 'reload':
                    page_failed = False
                    call('Page.reload')
                    loading_since = time.monotonic()
                    send(b'S', 'Caricamento...')
                elif action == 'previous':
                    history = call('Page.getNavigationHistory')
                    index = history.get('currentIndex', 0)
                    if index > 0:
                        page_failed = False
                        loading_since = time.monotonic()
                        send(b'S', 'Caricamento...')
                        call('Page.navigateToHistoryEntry', {'entryId': history['entries'][index - 1]['id']})
                elif action == 'text':
                    text = command.get('text', '')
                    if isinstance(text, str) and len(text.encode()) <= 2048:
                        call('Input.insertText', {'text': text})
                elif action == 'key':
                    key = command.get('key')
                    if key in ('Backspace', 'Enter', 'Tab', 'ArrowLeft', 'ArrowRight'):
                        code = {'Backspace': 8, 'Enter': 13, 'Tab': 9, 'ArrowLeft': 37, 'ArrowRight': 39}[key]
                        try:
                            call('Input.dispatchKeyEvent', {'type': 'keyDown', 'key': key,
                                 'windowsVirtualKeyCode': code, 'text': '\r' if key == 'Enter' else ''})
                        finally:
                            call('Input.dispatchKeyEvent', {'type': 'keyUp', 'key': key,
                                 'windowsVirtualKeyCode': code})
                elif action == 'keyboard' and isinstance(command.get('visible'), bool):
                    desired_height = 216 if command['visible'] else 480
                elif action == 'touch':
                    x, y = command.get('x'), command.get('y')
                    if isinstance(x, int) and isinstance(y, int) and 0 <= x < width and 0 <= y < viewport_height:
                        if player:
                            expression = f"document.elementFromPoint({x},{y})?.closest('a[href]')?.href"
                            try:
                                hit = call('Runtime.evaluate', {'expression': expression,
                                                               'returnByValue': True})
                                url = watch_url(hit.get('result', {}).get('value'))
                            except ReplyTimeout:
                                # Hit testing is read-only. The page still needs
                                # the original tap even if link detection is late.
                                url = None
                            if url:
                                try:
                                    player.start(url)
                                except OSError:
                                    send(b'S', 'Player video non disponibile.')
                                else:
                                    send(b'V', b'1')
                                    send(b'S', 'Video a schermo intero. Tocca per tornare.')
                                continue
                        try:
                            call('Input.dispatchTouchEvent', {'type': 'touchStart', 'touchPoints': [{'x': x, 'y': y}]})
                        finally:
                            call('Input.dispatchTouchEvent', {'type': 'touchEnd', 'touchPoints': []})
                elif action == 'scroll':
                    delta = command.get('delta')
                    if isinstance(delta, int) and abs(delta) <= 480:
                        call('Input.dispatchMouseEvent', {'type': 'mouseWheel', 'x': 512, 'y': viewport_height // 2,
                                                         'deltaX': 0, 'deltaY': delta})
                elif action == 'scrollbar':
                    phase, y = command.get('phase'), command.get('y')
                    if phase in ('down', 'move', 'up') and type(y) is int and 0 <= y < viewport_height:
                        if phase == 'down' or scrollbar_down:
                            scrollbar_down = phase != 'up'
                            pointer = {
                                'type': {'down': 'mousePressed', 'move': 'mouseMoved', 'up': 'mouseReleased'}[phase],
                                'x': 1000, 'y': y, 'button': 'left',
                                'buttons': 1 if scrollbar_down else 0, 'clickCount': 1}
                            if phase == 'up':
                                try:
                                    call('Input.dispatchMouseEvent', {**pointer, 'type': 'mouseMoved', 'buttons': 1})
                                finally:
                                    call('Input.dispatchMouseEvent', pointer)
                            else:
                                call('Input.dispatchMouseEvent', pointer)
            except ReplyTimeout:
                if youtube and action in ('youtube_play', 'youtube_clear'):
                    raise
                # Unknown command outcome: never replay clicks/navigation.
                # A busy browser can miss a browser-scope heartbeat as well.
                # The pipe reader reports EOF and transport faults independently.
                send(b'S', 'Pagina occupata. Puoi attendere o usare Back.')
                health_failed = True
                next_health = float('inf')
            # Drain events even while idle; never expose page messages in logs.
            phase = 'events'
            for _ in range(16):
                if browser.events.empty():
                    break
                event = browser.events.get_nowait()
                method = event.get('method')
                params = event.get('params', {})
                if youtube and (method in YoutubePage.events or method in
                                ('Page.frameNavigated', 'Page.frameStartedLoading', 'Page.loadEventFired')):
                    if event.get('sessionId') == session:
                        youtube.event(method, params)
                elif method == 'Page.loadEventFired':
                    loading_since = None
                    if not page_failed:
                        send(b'S', 'Pronto')
                        if os.environ.get('RADIO_BROWSER_TEST_DIAGNOSTICS') == '1':
                            loading_metrics(browser, session)
                elif method == 'Page.frameStartedLoading':
                    if event.get('params', {}).get('frameId') == main_frame and loading_since is None:
                        loading_since = time.monotonic()
                        page_failed = False
                        send(b'S', 'Caricamento...')
                elif method == 'Page.frameNavigated':
                    frame = event.get('params', {}).get('frame', {})
                    if not frame.get('parentId'):
                        main_frame = frame['id']
                        # Present the first paint of the new document immediately.
                        next_frame = 0
                        page_failed = bool(frame.get('unreachableUrl'))
                        # A queued load event from the welcome/previous page
                        # may have cleared the timer after navigate was sent.
                        # The committed main document establishes its own timer.
                        loading_since = None if page_failed else time.monotonic()
                        slow_notice = False
                        if page_failed:
                            send(b'S', 'Pagina non raggiungibile. Controlla indirizzo, rete e data della radio.')
                        current_url = frame.get('unreachableUrl') or frame.get('url', '')
                        send(b'U', current_url.encode('utf-8')[:2048].decode('utf-8', errors='ignore'))
                elif method == 'Page.navigatedWithinDocument':
                    # YouTube changes watch URLs with the History API while
                    # keeping the current document and its player alive.
                    params = event.get('params', {})
                    if params.get('frameId') == main_frame:
                        current_url = params.get('url', '')
                        send(b'U', current_url.encode('utf-8')[:2048].decode('utf-8', errors='ignore'))
                elif method == 'Page.javascriptDialogOpening':
                    call('Page.handleJavaScriptDialog', {'accept': False})
                    send(b'S', 'Finestra della pagina chiusa')
                elif method == 'Inspector.targetCrashed':
                    if os.environ.get('RADIO_BROWSER_TEST_DIAGNOSTICS') == '1':
                        print('BROWSER_RENDERER_CRASH event=1', file=sys.stderr, flush=True)
                    raise ProtocolError('Pagina terminata. Chiudi e riapri Browser.')
                elif method == 'Target.targetCreated':
                    info = event.get('params', {}).get('targetInfo', {})
                    if info.get('type') == 'page' and info.get('targetId') != target:
                        browser.call('Target.closeTarget', {'targetId': info['targetId']})
                elif method == 'Page.fileChooserOpened':
                    send(b'S', 'Selezione file non disponibile')
            if loading_since and not slow_notice and time.monotonic() - loading_since > 30:
                # A slow load is not evidence of a network failure. Keep input,
                # frames and Back available; do not abort valid ARM navigation.
                slow_notice = True
                send(b'S', 'Pagina lenta. Puoi attendere o tornare indietro.')
            # A cross-document navigation can temporarily have no active page.
            # Resize only after its load event, retaining the latest keyboard intent.
            if desired_height != viewport_height and loading_since is None:
                phase = 'resize'
                try:
                    # A reply timeout does not undo the written resize. Track
                    # the intended size so late matching frames can recover.
                    viewport_height = desired_height
                    call('Emulation.setDeviceMetricsOverride', {'width': 1024, 'height': desired_height,
                         'deviceScaleFactor': 1, 'mobile': False})
                    if viewport_height == 216:
                        call('Runtime.evaluate', {'expression':
                            'document.activeElement?.scrollIntoView({block:"center",behavior:"instant"})'})
                    # A static page can omit a new screencast frame after a
                    # resize. Restart capture once per viewport transition.
                    if os.environ.get('RADIO_BROWSER_PROBE_MODE') != 'pipe':
                        call('Page.stopScreencast')
                        call('Page.startScreencast', {'format': 'jpeg', 'quality': quality,
                             'maxWidth': 1024, 'maxHeight': 480, 'everyNthFrame': 1})
                    next_frame = 0
                except ReplyTimeout:
                    send(b'S', 'Pagina occupata. Chiudi e riapri la tastiera per riprovare.')
            # Never wait synchronously for a screenshot: input and lifecycle
            # events continue while the compositor produces its next frame.
            if capture and youtube and (pending_frame is None or time.monotonic() >= next_frame):
                event, acknowledgements = browser.take_frame()
                if event and youtube.accept_frame(event.get('params', {})):
                    discarded += max(0,len(acknowledgements)-1) + (pending_frame is not None)
                    pending_frame = event
                for scope, ident in acknowledgements:
                    try:
                        browser.call('Page.screencastFrameAck', {'sessionId': ident}, session=scope, timeout=2)
                    except ReplyTimeout:
                        pass
                if awaiting_ui and event:
                    next_frame = time.monotonic()+pacer.interval
            # YouTube keeps only the latest captured frame in the bridge.
            # LVGL separately returns the RGB buffer after its refresh.
            if capture and not (player and player.active) and not awaiting_ui and time.monotonic() >= next_frame:
                phase = 'frame'
                if youtube:
                    event,pending_frame,acknowledgements = pending_frame,None,[]
                else:
                    event,acknowledgements = browser.take_frame()
                params = event.get('params', {}) if event else {}
                if event and (not youtube or youtube.accept_frame(params)):
                    encoded = params.get('data', '')
                    if len(encoded) > MAX_FRAME * 4 // 3 + 4:
                        raise ProtocolError('Frame exceeds limit')
                    decode_start = time.monotonic()
                    frame = base64.b64decode(encoded, validate=True)
                    frame_width, height = jpeg_dimensions(frame)
                    # A frame from the previous viewport may be in flight.
                    if (frame_width, height) == (width, viewport_height):
                        transport_start = time.monotonic()
                        if youtube:
                            send(b'Y',struct.pack('<IHH',youtube.attempt,frame_width,height)+frame)
                        else:
                            send(b'F', frame)
                        if browser.diagnostics:
                            print('BROWSER_FRAME bytes=%d decode_ms=%.2f send_ms=%.2f interval_ms=%.2f bridge_drops=%d' %
                                  (len(frame), (transport_start-decode_start)*1000,
                                   (time.monotonic()-transport_start)*1000, pacer.interval*1000,discarded),
                                  file=sys.stderr, flush=True)
                        frame_sent_at = time.monotonic()
                        awaiting_ui = True
                        next_frame = frame_sent_at + pacer.interval
                for scope, ident in acknowledgements:
                    try:
                        browser.call('Page.screencastFrameAck', {'sessionId': ident}, session=scope, timeout=2)
                    except ReplyTimeout:
                        pass  # ACK written fully; never duplicate it.
            if commands.empty() and browser.events.empty():
                delay = .05
                if not awaiting_ui and next_frame > time.monotonic():
                    delay = min(delay, max(0, next_frame - time.monotonic()))
                wake.wait(delay)
    except (OSError, ValueError, KeyError, ProtocolError) as exc:
        if not graceful_stop.is_set():
            # No raw exception text: CDP errors can contain private page data.
            reason = {'UI unavailable': 'ui_write_deadline', 'Invalid JPEG': 'jpeg_header',
                'Invalid JPEG dimensions': 'jpeg_dimensions', 'Frame exceeds limit': 'frame_limit',
                'Pagina terminata. Chiudi e riapri Browser.': 'renderer_crash'}.get(str(exc), 'protocol')
            if args.youtube_page:
                phases = {'startup': 1, 'health': 2, 'command': 3, 'events': 4, 'frame': 5}
                print('BROWSER_YOUTUBE_FAILURE phase_code=%d reason_code=%d code=%d' %
                      (phases.get(phase, 0), 1 if isinstance(exc,ReplyTimeout) else 2,
                       browser.last_error_code if browser else 0),file=sys.stderr,flush=True)
            print('BROWSER_BRIDGE_FAILURE type=%s phase=%s reason=%s transport=%s method=%s code=%d events=%d responses=%d' %
                (type(exc).__name__, phase, reason, browser.failure_kind or 'none' if browser else 'none',
                 browser.last_method if browser else 'none', browser.last_error_code if browser else 0,
                 browser.events.qsize() if browser else 0, browser.responses.qsize() if browser else 0),
                file=sys.stderr, flush=True)
        if not stop.is_set():
            try:
                send(b'S', 'Browser non disponibile. Chiudi e riapri per riprovare.')
            except (OSError, ProtocolError):
                pass
        return 0 if graceful_stop.is_set() else 1
    finally:
        stop.set()
        command_reader.join(timeout=1)
        if player:
            player.close()
        if browser:
            browser.close()
        shutil.rmtree(session_dir)
    return 0 if graceful_stop.is_set() else 1


if __name__ == '__main__':
    sys.exit(main())
