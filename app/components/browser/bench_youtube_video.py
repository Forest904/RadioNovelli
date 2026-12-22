"""Compare video decoding with and without JPEG capture on a local clip."""
import argparse
from functools import partial
from http.server import SimpleHTTPRequestHandler, ThreadingHTTPServer
import json
from pathlib import Path
import shutil
import statistics
import tempfile
import threading
import time

from cdp import Chromium

PAGE = """<!doctype html><meta charset="utf-8">
<style>html,body{margin:0;background:#000;height:100%}video{width:100%;height:100%}
button{position:absolute;top:10px;left:10px;z-index:1}</style>
<button id="play" onclick="clip.play();this.hidden=true">Play</button>
<video id="clip" preload="auto" src="clip"></video>
<script>
let previous,frames=0,maxGap=0,waiting=0,bufferMs=0,started=false;
clip.addEventListener("waiting",()=>{if(started && !waiting) waiting=performance.now()});
clip.addEventListener("playing",()=>{
  if(waiting) bufferMs+=performance.now()-waiting;
  waiting=0;started=true;
});
function frame(now) {
  if(previous) maxGap=Math.max(maxGap,now-previous);
  previous=now;
  frames++;
  clip.requestVideoFrameCallback(frame);
}
clip.requestVideoFrameCallback(frame);
window.sample=()=>{
  const q=clip.getVideoPlaybackQuality();
  return {position:clip.currentTime,duration:clip.duration,ended:clip.ended,
    decoded:q.totalVideoFrames,dropped:q.droppedVideoFrames,frames,
    maxGapMs:maxGap,bufferMs,audioBytes:clip.webkitAudioDecodedByteCount};
};
</script>"""


class Fixture(SimpleHTTPRequestHandler):
    def __init__(self, *args, directory):
        super().__init__(*args, directory=directory)

    def guess_type(self, path):
        if Path(path).name == 'clip':
            return self.server.media_type
        return super().guess_type(path)

    def log_message(self, *_):
        pass


def compare(executable, url, profile, geometry, capture, wayland):
    width, height = geometry
    with Chromium(executable, profile, wayland=wayland) as browser:
        target = browser.call('Target.createTarget', {'url': url})['targetId']
        session = browser.call('Target.attachToTarget', {'targetId': target, 'flatten': True})['sessionId']

        def call(method, params=None):
            return browser.call(method, params, session=session, timeout=3)

        def evaluate(expression):
            return call('Runtime.evaluate', {'expression': expression, 'returnByValue': True})['result'].get('value')

        call('Emulation.setDeviceMetricsOverride', {'width': width, 'height': height,
                                                   'deviceScaleFactor': 1, 'mobile': False})
        deadline = time.monotonic() + 15
        while not evaluate('document.querySelector("video")?.readyState >= 2'):
            if time.monotonic() >= deadline:
                raise RuntimeError('Local clip failed to load')
            time.sleep(.025)
        if capture:
            call('Page.startScreencast', {'format': 'jpeg', 'quality': 65,
                                          'maxWidth': width, 'maxHeight': height, 'everyNthFrame': 1})
        started = time.monotonic()
        for action in ('mousePressed', 'mouseReleased'):
            call('Input.dispatchMouseEvent', {'type': action, 'x': 24, 'y': 18,
                                              'button': 'left', 'clickCount': 1})
        first_frame = None
        frames = bytes_sent = replaced = 0
        last_capture = None
        capture_intervals = []
        next_sample = started
        deadline = started + max(20, 2 * evaluate('clip.duration'))
        while time.monotonic() < deadline:
            event, acknowledgements = browser.take_frame()
            if event:
                body = event['params']
                frames += 1
                bytes_sent += len(body['data'])
                replaced += max(0, len(acknowledgements) - 1)
                capture_time = body.get('metadata', {}).get('timestamp')
                if last_capture is not None and capture_time is not None:
                    capture_intervals.append((capture_time-last_capture)*1000)
                last_capture = capture_time
            for scope, ident in acknowledgements:
                browser.call('Page.screencastFrameAck', {'sessionId': ident}, session=scope, timeout=3)
            now = time.monotonic()
            if now >= next_sample:
                metrics = evaluate('sample()')
                next_sample = now+.05
                if metrics['frames'] and first_frame is None:
                    first_frame = round((now-started)*1000, 1)
                if metrics['ended']:
                    if capture:
                        call('Page.stopScreencast')
                    assert metrics['decoded'] and metrics['frames'] and metrics['audioBytes']
                    interval = statistics.median(capture_intervals) if capture_intervals else None
                    return dict(metrics, geometry=geometry, capture=capture, wayland=wayland,
                                firstFrameObservedMs=first_frame, elapsedMs=round((now-started)*1000,1),
                                captured=frames, capturedBase64Bytes=bytes_sent,
                                captureIntervalMedianMs=interval, capturesReplaced=replaced)
            time.sleep(.01)
        raise RuntimeError('Local clip did not reach EOF')


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--executable', required=True)
    parser.add_argument('--clip', type=Path, required=True)
    parser.add_argument('--media-type', default='video/mp4')
    parser.add_argument('--wayland', action='store_true')
    args = parser.parse_args()
    with tempfile.TemporaryDirectory() as work:
        root = Path(work)
        (root/'index.html').write_text(PAGE)
        shutil.copyfile(args.clip,root/'clip')
        handler = partial(Fixture, directory=work)
        with ThreadingHTTPServer(('127.0.0.1',0),handler) as server:
            server.media_type = args.media_type
            runner = threading.Thread(target=server.serve_forever)
            runner.start()
            url = f'http://127.0.0.1:{server.server_port}/'
            try:
                modes = [((1024,480),False)]
                if not args.wayland:
                    modes.extend((geometry,True) for geometry in ((1024,480),(854,480),(640,360)))
                for i,(geometry,capture) in enumerate(modes):
                    print(json.dumps(compare(args.executable,url,root/f'profile-{i}',
                                             geometry,capture,args.wayland),sort_keys=True),flush=True)
            finally:
                server.shutdown()
                runner.join()


if __name__ == '__main__':
    main()
