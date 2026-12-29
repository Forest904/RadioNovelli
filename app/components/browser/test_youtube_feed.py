"""Exercise the dedicated bridge with a loopback replacement for YouTube."""
import argparse
from http.server import BaseHTTPRequestHandler, ThreadingHTTPServer
import json
import os
from pathlib import Path
import select
import shutil
import struct
import subprocess
import tempfile
import threading
import time

from bridge import jpeg_dimensions

ROOT = Path(__file__).resolve().parents[3]
BRIDGE = Path(__file__).with_name('bridge.py')
PAGE = (ROOT / 'server/radio/templates/youtube_player.html').read_text()

FAKE_API = b'''
window.YT = {Player: class {
    constructor(frame, {events}) {
        this.frame = frame;
        this.clicks = 0;
        this.listener = (event) => {
            if (event.source === frame.contentWindow && event.data === 'fixture_video_ended')
                events.onStateChange({data: 0});
            if (event.source === frame.contentWindow && event.data === 'fixture_playing') {
                this.clicks++;
                if (this.clicks === 2) events.onStateChange({data: 2});
                else if (this.clicks === 4) events.onError({data: 5});
                else {
                    events.onStateChange({data: 3});
                    setTimeout(() => events.onStateChange({data: 1}), 100);
                }
            }
        };
        window.addEventListener('message', this.listener);
        frame.addEventListener('load', () => {
            events.onReady();
            setTimeout(() => events.onAutoplayBlocked(), 120);
        }, {once: true});
    }
    getCurrentTime() { return 1.25; }
    getDuration() { return 19; }
    getVideoLoadedFraction() { return .75; }
    destroy() {
        window.removeEventListener('message', this.listener);
        this.frame.remove();
    }
}};
window.onYouTubeIframeAPIReady();
'''
FAKE_IFRAME = b'''
<body style="margin:0;background:#acdde3">
<button id="play" style="position:absolute;inset:30px;width:200px;height:80px">Play</button>
<script>
play.onclick = () => {
    document.body.style.background = '#194a1c';
    setInterval(() => { play.style.opacity = play.style.opacity == '0.5' ? '1' : '0.5'; }, 100);
    parent.postMessage('fixture_playing', '*');
};
</script>
'''

VIDEO_IFRAME = b'''
<body style="margin:0;background:#000">
<video id="clip" src="/clip.mp4" style="width:100%;height:100%;object-fit:contain" preload="auto"></video>
<button id="play" style="position:absolute;left:30px;top:30px;width:200px;height:80px">Play</button>
<script>
play.onclick = () => { clip.play(); play.hidden = true; };
clip.addEventListener('playing', () => parent.postMessage('fixture_playing', '*'), {once:true});
clip.addEventListener('ended', () => parent.postMessage('fixture_video_ended', '*'));
</script>
'''


AUTO_API = b'''
window.YT = {Player: class {
    constructor(frame, {events}) {
        this.frame = frame;
        this.listener = event => {
            if (event.source !== frame.contentWindow) return;
            if (event.data === 'fixture_blocked') events.onAutoplayBlocked();
            if (event.data === 'fixture_playing') events.onStateChange({data: 1});
            if (event.data === 'fixture_video_ended') events.onStateChange({data: 0});
        };
        window.addEventListener('message', this.listener);
    }
    destroy() {
        window.removeEventListener('message', this.listener);
        this.frame.remove();
    }
}};
window.onYouTubeIframeAPIReady();
'''


AUTO_IFRAME = b'''
<body style="margin:0;background:black">
<video id="clip" src="/clip.webm" playsinline></video>
<script>
clip.addEventListener('ended', () => parent.postMessage('fixture_video_ended', '*'));
clip.play().then(() => {
    let first;
    function frame(now, metadata) {
        first ??= metadata.mediaTime;
        if (metadata.mediaTime > first && metadata.width === 854 && metadata.height === 480)
            parent.postMessage('fixture_playing', '*');
        else clip.requestVideoFrameCallback(frame);
    }
    clip.requestVideoFrameCallback(frame);
}).catch(() => parent.postMessage('fixture_blocked', '*'));
</script>
'''


class Fixture(BaseHTTPRequestHandler):
    def do_GET(self):
        if self.path == '/youtube/player/':
            origin = f'http://localhost:{self.server.server_port}'
            content = PAGE.replace('https://www.youtube.com', origin).encode()
            content_type = 'text/html'
        elif self.path == '/iframe_api':
            content = AUTO_API if self.server.auto else FAKE_API
            content_type = 'text/javascript'
        elif self.path.startswith('/embed/'):
            content = VIDEO_IFRAME if self.server.clip else FAKE_IFRAME
            if self.server.auto:
                content = AUTO_IFRAME
            content_type = 'text/html'
        elif self.path in ('/clip.mp4', '/clip.webm') and self.server.clip:
            with self.server.clip.open('rb') as clip:
                self.send_response(200)
                self.send_header('Content-Type', 'video/webm' if self.server.auto else 'video/mp4')
                self.send_header('Content-Length', str(self.server.clip.stat().st_size))
                self.end_headers()
                shutil.copyfileobj(clip, self.wfile)
            return
        else:
            self.send_error(404)
            return
        self.send_response(200)
        self.send_header('Content-Type', content_type)
        self.send_header('Content-Length', str(len(content)))
        self.end_headers()
        self.wfile.write(content)

    def log_message(self, *_):
        pass


def read_exact(pipe, size, deadline):
    data = bytearray()
    while len(data) < size:
        remaining = deadline - time.monotonic()
        if remaining <= 0 or not select.select([pipe], [], [], remaining)[0]:
            raise TimeoutError('No worker packet')
        chunk = os.read(pipe.fileno(), size - len(data))
        if not chunk:
            raise RuntimeError('Worker closed before the expected packet')
        data.extend(chunk)
    return data


def exercise_bridge(chromium, url, runtime, capture, wayland=False, clip=False, auto=False):
    dimensions = tuple(map(int, capture.split('x')))
    command = ['python3', str(BRIDGE), '--executable', chromium,
               '--runtime', runtime, '--youtube-page', url, '--youtube-capture', capture]
    if wayland:
        command.append('--youtube-wayland' if wayland == 'direct' else '--youtube-wayland-probe')
    with tempfile.TemporaryFile() as log, subprocess.Popen(
            command, stdin=subprocess.PIPE, stdout=subprocess.PIPE, stderr=log if auto else None,
            env=dict(os.environ, RADIO_BROWSER_TEST_DIAGNOSTICS='1') if auto else None) as worker:
        def send(command, **fields):
            worker.stdin.write(json.dumps(dict(command=command, **fields)).encode() + b'\n')
            worker.stdin.flush()

        def wait_for(packet, value, *, allow_frames=True):
            deadline = time.monotonic() + (30 if clip else 8)
            while True:
                header = read_exact(worker.stdout, 5, deadline)
                kind, length = struct.unpack('<cI', header)
                assert 0 < length <= 4 * 1024 * 1024
                data = read_exact(worker.stdout, length, deadline)
                if auto and kind == b'M' and data[0] in (3, 8):
                    raise AssertionError('Autoplay blocked or playback failed')
                if kind == b'Y':
                    assert allow_frames and not wayland, 'Unexpected screencast frame'
                    attempt,width,height=struct.unpack('<IHH',data[:8])
                    assert attempt in (1,2) and (width,height)==dimensions
                    assert jpeg_dimensions(data[8:]) == dimensions
                    send('frame_ready')
                if kind == packet and (value is None or value == data):
                    return

        try:
            wait_for(b'R', b'1', allow_frames=False)
            assert not select.select([worker.stdout], [], [], .25)[0]
            for attempt in ((1,) if clip else (1, 2)):
                send('youtube_play', video='dQw4w9WgXcQ', attempt=attempt)
                if not auto:
                    wait_for(b'M', struct.pack('<BI', 3, attempt))
                    send('touch', x=174, y=60)
                wait_for(b'M', struct.pack('<BI', 4, attempt))
                if not wayland:
                    wait_for(b'Y', None)
                if wayland == 'direct' and not clip and attempt == 1:
                    send('touch', x=174, y=60)
                    wait_for(b'M', struct.pack('<BI', 5, attempt))
                    send('touch', x=174, y=60)
                    wait_for(b'M', struct.pack('<BI', 6, attempt))
                    wait_for(b'M', struct.pack('<BI', 4, attempt))
                    send('touch', x=174, y=60)
                    wait_for(b'M', struct.pack('<BI', 8, attempt))
                if clip:
                    wait_for(b'M', struct.pack('<BI', 7, attempt))
                send('youtube_clear')
                wait_for(b'M', struct.pack('<BI', 0, 0))
                assert not select.select([worker.stdout], [], [], .25)[0]
            worker.stdin.close()
            assert worker.wait(timeout=8) == 0
            assert not list(Path(runtime).iterdir())
            if auto:
                log.seek(0)
                diagnostics = log.read()
                assert b'method=Target.attachToTarget ' in diagnostics
                assert b'method=Target.createTarget ' not in diagnostics, 'Second window created'
                assert b'method=Page.startScreencast ' not in diagnostics
        finally:
            if worker.poll() is None:
                worker.kill()


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--executable', required=True)
    parser.add_argument('--simulator')
    parser.add_argument('--autoplay-webm', type=Path, help='Check 854x480 video frames without a touch')
    parser.add_argument('--clip', type=Path, help='Run the 19 s clip through both simulator capture sizes')
    display = parser.add_mutually_exclusive_group()
    display.add_argument('--wayland', action='store_true', help='Use the Wayland probe mode')
    display.add_argument('--direct-wayland', action='store_true', help='Use the production bridge mode')
    args = parser.parse_args()
    if args.autoplay_webm:
        if not args.direct_wayland or args.clip or args.simulator:
            parser.error('--autoplay-webm requires --direct-wayland alone')
        args.clip = args.autoplay_webm
    if args.clip and not (args.simulator or args.direct_wayland):
        parser.error('--clip requires a simulator or --direct-wayland')
    with ThreadingHTTPServer(('127.0.0.1', 0), Fixture) as server, tempfile.TemporaryDirectory() as runtime:
        server.clip = args.clip
        server.auto = bool(args.autoplay_webm)
        thread = threading.Thread(target=server.serve_forever)
        thread.start()
        try:
            url = f'http://127.0.0.1:{server.server_port}/youtube/player/'
            if args.direct_wayland:
                exercise_bridge(args.executable, url, runtime, '854x480', wayland='direct',
                                clip=bool(args.clip), auto=server.auto)
                print('YOUTUBE_DIRECT_WAYLAND PASS navigation, Play, clear, cleanup, no screencast')
            elif args.clip:
                for capture in ('1024x480', '854x480'):
                    env = dict(os.environ, SDL_VIDEODRIVER='dummy', RADIO_BROWSER_EXECUTABLE=args.executable,
                               RADIO_BROWSER_RUNTIME=runtime, RADIO_YOUTUBE_TEST_PAGE=url,
                               RADIO_YOUTUBE_TEST_VIDEO='1', RADIO_YOUTUBE_CAPTURE=capture)
                    subprocess.run([args.simulator, '--youtube-test'], env=env, check=True, timeout=40)
            elif args.wayland:
                exercise_bridge(args.executable, url, runtime, '1024x480', wayland=True)
                print('YOUTUBE_WAYLAND PASS warm shell, simulated Play, two clears, no screencast')
            else:
                for capture in ('1024x480','854x480','640x360'):
                    exercise_bridge(args.executable, url, runtime, capture)
                print('YOUTUBE_BRIDGE PASS warm shell, simulated Play, frames, two clears and cleanup')
            if args.simulator and not args.clip:
                # The host simulator deliberately SIGKILLs a worker. The target
                # instead drops the whole private tmpfs on supervisor exit.
                with tempfile.TemporaryDirectory() as simulator_runtime:
                    env = dict(os.environ, SDL_VIDEODRIVER='dummy', RADIO_BROWSER_EXECUTABLE=args.executable,
                               RADIO_BROWSER_RUNTIME=simulator_runtime, RADIO_YOUTUBE_TEST_PAGE=url,
                               RADIO_YOUTUBE_CAPTURE='640x360')
                    if args.direct_wayland:
                        env['RADIO_YOUTUBE_TEST_DIRECT'] = '1'
                    subprocess.run([args.simulator, '--youtube-test'], env=env, check=True, timeout=60)
        finally:
            server.shutdown()
            thread.join()


if __name__ == '__main__':
    main()
