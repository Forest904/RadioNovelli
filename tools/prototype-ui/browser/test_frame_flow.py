"""Real host Chromium: animated frames, 5 FPS target and slow consumer.

Only synthetic local pixels; no radio, credentials or external requests.
"""
from bridge import jpeg_dimensions
import argparse
import os
import http.server
import json
from pathlib import Path
import select
import struct
import subprocess
import tempfile
import threading
import time

parser = argparse.ArgumentParser(description=__doc__)
parser.add_argument('--executable', required=True)
args = parser.parse_args()


class Fixture(http.server.BaseHTTPRequestHandler):
    def do_GET(self):
        body = b'''<canvas id="c" width="1024" height="480"></canvas><script>
        const ctx=c.getContext('2d');let n=0;
        function draw(){ctx.fillStyle='hsl('+((n++)%360)+',60%,60%)';
        ctx.fillRect(0,0,1024,480);requestAnimationFrame(draw)}draw();</script>'''
        self.send_response(200)
        self.send_header('Content-Type', 'text/html')
        self.send_header('Content-Length', str(len(body)))
        self.end_headers()
        self.wfile.write(body)

    def log_message(self, *_):
        pass


server = http.server.ThreadingHTTPServer(('127.0.0.1', 0), Fixture)
thread = threading.Thread(target=server.serve_forever)
thread.start()
try:
    with tempfile.TemporaryDirectory() as runtime:
        worker = subprocess.Popen(['/usr/bin/python3', str(Path(__file__).with_name('bridge.py')),
            '--executable', args.executable, '--runtime', runtime],
            stdin=subprocess.PIPE, stdout=subprocess.PIPE)

        def command(value):
            worker.stdin.write(json.dumps(value).encode() + b'\n')
            worker.stdin.flush()

        def exact(size):
            data = b''
            deadline = time.monotonic() + 15
            while len(data) < size:
                assert time.monotonic() < deadline, 'Frame deadline exceeded'
                if select.select([worker.stdout], [], [], .1)[0]:
                    part = __import__('os').read(worker.stdout.fileno(), size-len(data))
                    assert part, 'Worker unexpectedly exited'
                    data += part
            return data

        def frame():
            while True:
                header = exact(5)
                length = struct.unpack('<I', header[1:])[0]
                assert 0 < length <= 4*1024*1024
                data = exact(length)
                if header[:1] == b'F':
                    assert jpeg_dimensions(data)[0] == 1024
                    return time.monotonic()
                assert b'Browser non disponibile' not in data

        try:
            frame()
            command({'command': 'frame_ready'})
            command({'command': 'navigate', 'text': 'http://127.0.0.1:%d/' % server.server_port})
            times = []
            for _ in range(16):
                times.append(frame())
                command({'command': 'frame_ready'})
            intervals = [b-a for a,b in zip(times[3:], times[4:])]
            assert min(intervals) >= (.18 if os.environ.get('RADIO_BROWSER_FRAME_PROFILE') == 'baseline' else .04), intervals
            assert sum(intervals)/len(intervals) < .4, intervals
            frame()
            # Withholding ACK simulates a slow UI. It must not receive pixels
            # indefinitely, nor block command processing in the bridge.
            time.sleep(1)
            command({'command': 'navigate', 'text': 'file:///forbidden'})
            while True:
                header = exact(5)
                data = exact(struct.unpack('<I', header[1:])[0])
                assert header[:1] != b'F', 'Unbounded frame producer'
                if header[:1] == b'S' and b'http' in data.lower():
                    break
            command({'command': 'frame_ready'})
            frame()
            worker.stdin.close()
            assert worker.wait(timeout=8) == 0
            assert not list(Path(runtime).iterdir())
            print('PASS frame flow: mean_interval_ms=%d min_ms=%d max_ms=%d slow_UI_commands=responsive cleanup=ok' %
                  (1000*sum(intervals)/len(intervals),1000*min(intervals),1000*max(intervals)))
        finally:
            if worker.poll() is None:
                worker.kill(); worker.wait()
            worker.stdout.close()
finally:
    server.shutdown(); server.server_close(); thread.join()
