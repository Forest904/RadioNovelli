"""Decode moving H.264 and AAC in the real host browser using loopback only."""
import argparse
from functools import partial
from http.server import SimpleHTTPRequestHandler, ThreadingHTTPServer
from pathlib import Path
import subprocess
import tempfile
import threading
import time

from cdp import Chromium


def test_clip(executable):
    with tempfile.TemporaryDirectory() as directory:
        root = Path(directory)
        subprocess.run([
            'ffmpeg', '-nostdin', '-loglevel', 'error', '-f', 'lavfi', '-i',
            'testsrc2=size=426x240:rate=25', '-f', 'lavfi', '-i',
            'sine=frequency=440:sample_rate=48000', '-t', '6', '-c:v', 'libx264',
            '-pix_fmt', 'yuv420p', '-profile:v', 'baseline', '-c:a', 'aac',
            '-movflags', '+faststart', str(root / 'clip.mp4')], check=True)
        (root / 'index.html').write_text(
            '<video id="clip" controls src="clip.mp4"></video>'
            '<button id="play" onclick="clip.play()">Play</button>')
        server = ThreadingHTTPServer(('127.0.0.1', 0),
                                     partial(SimpleHTTPRequestHandler, directory=directory))
        thread = threading.Thread(target=server.serve_forever)
        thread.start()
        try:
            with tempfile.TemporaryDirectory() as profile, Chromium(executable, profile) as browser:
                url = f'http://127.0.0.1:{server.server_port}/'
                target = browser.call('Target.createTarget', {'url': url})['targetId']
                session = browser.call('Target.attachToTarget',
                                       {'targetId': target, 'flatten': True})['sessionId']

                def evaluate(expression):
                    result = browser.call('Runtime.evaluate', {
                        'expression': expression, 'returnByValue': True}, session=session)
                    return result['result'].get('value')

                deadline = time.monotonic() + 15
                while not evaluate('document.querySelector("video")?.readyState >= 2'):
                    if time.monotonic() >= deadline:
                        raise RuntimeError('Local H.264/AAC clip failed to load')
                    time.sleep(.1)
                assert evaluate('clip.paused && clip.currentTime === 0')
                x, y = evaluate('(()=>{const r=play.getBoundingClientRect();'
                                'return [r.x+r.width/2,r.y+r.height/2]})()')
                for action in ('mousePressed', 'mouseReleased'):
                    browser.call('Input.dispatchMouseEvent', {
                        'type': action, 'x': x, 'y': y, 'button': 'left', 'clickCount': 1},
                        session=session)
                deadline = time.monotonic() + 12
                while time.monotonic() < deadline:
                    metrics = evaluate('[clip.currentTime,clip.videoWidth,clip.videoHeight,'
                                       'clip.getVideoPlaybackQuality().totalVideoFrames,'
                                       'clip.webkitAudioDecodedByteCount]')
                    seconds, width, height, frames, audio = metrics
                    if seconds >= 2 and (width, height) == (426, 240) and frames >= 40 and audio:
                        print('PASS host H.264/AAC', metrics)
                        return
                    time.sleep(.1)
                raise RuntimeError(f'Playback failed: {metrics}')
        finally:
            server.shutdown()
            thread.join()
            server.server_close()


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--executable', required=True)
    test_clip(parser.parse_args().executable)
