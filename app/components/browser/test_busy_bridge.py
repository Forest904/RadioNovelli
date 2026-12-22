"""Real bridge: renderer reply timeout, no replay, recovery and prompt Back.

Local fixture only; no radio or Internet. Two clicks each execute one finite
busy loop; the second is interrupted by closing the browser.
"""
import argparse
import http.server
import json
import os
from pathlib import Path
import select
import struct
import subprocess
import tempfile
import threading
import time

p = argparse.ArgumentParser(description=__doc__)
p.add_argument('--executable', required=True)
args = p.parse_args()


class Fixture(http.server.BaseHTTPRequestHandler):
    hits = 0

    def do_GET(self):
        if self.path == '/clicked':
            Fixture.hits += 1
        body = b'''<button style="position:absolute;left:0;top:0;width:400px;height:150px"
        onclick="fetch('/clicked');const end=Date.now()+6000;while(Date.now()<end){};
        this.style.background='red'">Busy</button>'''
        self.send_response(200)
        self.send_header('Content-Length', str(len(body)))
        self.end_headers()
        self.wfile.write(body)

    def log_message(self, *_):
        pass


server = http.server.ThreadingHTTPServer(('127.0.0.1', 0), Fixture)
threading.Thread(target=server.serve_forever, daemon=True).start()
try:
    with tempfile.TemporaryDirectory() as runtime:
        worker = subprocess.Popen(['/usr/bin/python3', str(Path(__file__).with_name('bridge.py')),
            '--executable', args.executable, '--runtime', runtime], stdin=subprocess.PIPE, stdout=subprocess.PIPE)
        pending = bytearray()

        def send(value):
            worker.stdin.write(json.dumps(value).encode() + b'\n')
            worker.stdin.flush()

        def until(predicate, seconds=20):
            deadline = time.monotonic() + seconds
            while time.monotonic() < deadline:
                if not select.select([worker.stdout], [], [], .1)[0]:
                    continue
                part = os.read(worker.stdout.fileno(), 65536)
                assert part, 'Bridge exited'
                pending.extend(part)
                while len(pending) >= 5:
                    size = struct.unpack('<I', pending[1:5])[0]
                    assert size <= 4*1024*1024
                    if len(pending) < size+5:
                        break
                    kind, body = bytes(pending[:1]), bytes(pending[5:size+5])
                    del pending[:size+5]
                    assert b'Browser non disponibile' not in body
                    if kind == b'F':
                        send({'command': 'frame_ready'})
                    if predicate(kind, body):
                        return
            raise AssertionError('Expected bridge response missing')

        try:
            until(lambda k, b: k == b'F')
            send({'command': 'navigate', 'text': f'http://127.0.0.1:{server.server_port}/'})
            until(lambda k, b: k == b'S' and b == b'Pronto')
            until(lambda k, b: k == b'F')
            send({'command': 'touch', 'x': 100, 'y': 70})
            until(lambda k, b: k == b'S' and b'Pagina occupata' in b)
            until(lambda k, b: k == b'F')
            assert Fixture.hits == 1, Fixture.hits
            send({'command': 'touch', 'x': 100, 'y': 70})
            time.sleep(.3)
            started = time.monotonic()
            send({'command': 'close'})
            assert worker.wait(timeout=3) == 0
            assert time.monotonic()-started < 2
            assert not list(Path(runtime).iterdir())
            print('PASS: busy renderer survives timeout, click not replayed, frames resume, close <2s, profile removed')
        finally:
            if worker.poll() is None:
                worker.kill()
                worker.wait()
finally:
    server.shutdown()
    server.server_close()
