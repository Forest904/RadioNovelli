"""Local slow resource must survive the 30 s warning and finish loading."""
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

p=argparse.ArgumentParser(description=__doc__);p.add_argument('--executable',required=True);args=p.parse_args()
class Fixture(http.server.BaseHTTPRequestHandler):
    def do_GET(self):
        if self.path=='/slow': time.sleep(33)
        data=b'<!doctype html><title>Slow fixture</title><img src="/slow">' if self.path=='/' else b'X'
        self.send_response(200);self.send_header('Content-Length',str(len(data)));self.end_headers();self.wfile.write(data)
    def log_message(self,*_): pass
server=http.server.ThreadingHTTPServer(('127.0.0.1',0),Fixture)
threading.Thread(target=server.serve_forever,daemon=True).start()
try:
 with tempfile.TemporaryDirectory() as runtime:
    worker=subprocess.Popen(['/usr/bin/python3',str(Path(__file__).with_name('bridge.py')),
        '--executable',args.executable,'--runtime',runtime],stdin=subprocess.PIPE,stdout=subprocess.PIPE)
    try:
        deadline=time.monotonic()+55;buffer=bytearray();navigated=warned=loaded=committed=False
        def send(value): worker.stdin.write(json.dumps(value).encode()+b'\n');worker.stdin.flush()
        while time.monotonic()<deadline and not loaded:
            if not select.select([worker.stdout],[],[],.1)[0]: continue
            chunk=os.read(worker.stdout.fileno(),65536);assert chunk,'worker exited';buffer.extend(chunk)
            while len(buffer)>=5:
                size=struct.unpack('<I',buffer[1:5])[0]
                if len(buffer)<size+5: break
                kind=buffer[:1];data=bytes(buffer[5:5+size]);del buffer[:5+size]
                if kind==b'F': send({'command':'frame_ready'})
                if kind==b'U' and b'127.0.0.1' in data: committed=True
                if kind==b'S':
                    assert b'interrotto' not in data and b'non disponibile' not in data,data
                    if b'Inserisci' in data and not navigated:
                        send({'command':'navigate','text':f'http://127.0.0.1:{server.server_port}/'});navigated=True
                    if b'Pagina lenta' in data: warned=True
                    if data==b'Pronto' and committed: loaded=True
        assert warned and loaded,(warned,loaded)
        send({'command':'close'});assert worker.wait(timeout=5)==0
        assert not list(Path(runtime).iterdir())
    finally:
        if worker.poll() is None: worker.kill();worker.wait()
finally: server.shutdown();server.server_close()
print('PASS: 33 s local load warns without abort, then ready and clean close')
