"""Local bridge scrollbar drag, dynamic document, keyboard viewport and cleanup."""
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
p.add_argument('--output', type=Path, required=True)
args = p.parse_args()
args.output.mkdir(parents=True, exist_ok=True)


class Fixture(http.server.BaseHTTPRequestHandler):
    position = 0
    def do_GET(self):
        if self.path.startswith('/position?'):
            Fixture.position = int(self.path.split('?')[1])
        body = b'''<!doctype html><style>body{margin:0;background:linear-gradient(#faf6ef,#f2d4bc);height:3200px;font:32px sans-serif}</style>
        <h1>Pagina lunga</h1><p>Trascina la barra laterale</p>
        <script>onscroll=()=>fetch('/position?'+Math.round(scrollY));
        setTimeout(()=>document.body.style.height='4800px',1200);</script>'''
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
                        (args.output/'scrollbar.jpg').write_bytes(body)
                        send({'command': 'frame_ready'})
                    if predicate(kind, body):
                        return
            raise AssertionError('Expected bridge response missing')

        try:
            until(lambda k, b: k == b'F')
            send({'command': 'navigate', 'text': f'http://127.0.0.1:{server.server_port}/'})
            until(lambda k, b: k == b'S' and b == b'Pronto')
            until(lambda k, b: k == b'F')
            (args.output/'scrollbar-top.jpg').write_bytes((args.output/'scrollbar.jpg').read_bytes())
            time.sleep(1.5)
            send({'command': 'scrollbar', 'phase': 'down', 'y': 20})
            for y in range(30, 330, 3):
                send({'command': 'scrollbar', 'phase': 'move', 'y': y})
            send({'command': 'scrollbar', 'phase': 'up', 'y': 330})
            until(lambda k,b: k==b'F' and Fixture.position>1000)
            print('Down position:', Fixture.position)
            send({'command': 'keyboard', 'visible': True})
            from bridge import jpeg_dimensions
            until(lambda k,b: k==b'F' and jpeg_dimensions(b)==(1024,216))
            send({'command': 'keyboard', 'visible': False})
            until(lambda k,b: k==b'F' and jpeg_dimensions(b)==(1024,480))
            # Click at top of track, then navigate again to exercise reinjection.
            send({'command': 'scrollbar', 'phase': 'down', 'y': 5})
            send({'command': 'scrollbar', 'phase': 'up', 'y': 5})
            send({'command': 'navigate', 'text': f'http://127.0.0.1:{server.server_port}/again'})
            until(lambda k,b: k==b'S' and b==b'Pronto')
            until(lambda k,b: k==b'F')
            Fixture.position=0
            send({'command': 'scrollbar', 'phase': 'down', 'y': 20})
            send({'command': 'scrollbar', 'phase': 'up', 'y': 280})
            until(lambda k,b: k==b'F' and Fixture.position>500)
            send({'command': 'close'})
            assert worker.wait(timeout=3)==0
            assert not list(Path(runtime).iterdir())
            print('PASS: native scrollbar, coalesced drag, growing document, keyboard resize, navigation and cleanup')
        finally:
            if worker.poll() is None:
                worker.kill()
                worker.wait()
finally:
    server.shutdown()
    server.server_close()
