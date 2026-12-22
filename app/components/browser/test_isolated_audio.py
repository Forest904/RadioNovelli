"""Privileged HOST mount-namespace fixture. No radio or physical audio devices.

Run only inside test-isolation.sh. Synthetic WebAudio starts via a touch event.
"""
import argparse
import http.server
import json
import os
from pathlib import Path
import select
import struct
import subprocess
import threading
import time
import tempfile

parser=argparse.ArgumentParser(description=__doc__)
parser.add_argument('--launcher',required=True)
parser.add_argument('--codec', choices=('vp8','vp9'), default='vp8')
args=parser.parse_args()
media=tempfile.TemporaryDirectory()
clip=Path(media.name)/'clip.webm'
subprocess.run(['ffmpeg','-v','error','-f','lavfi','-i','testsrc2=size=320x180:rate=15',
    '-f','lavfi','-i','sine=frequency=440:sample_rate=48000','-t','8',
    '-c:v','libvpx-vp9' if args.codec=='vp9' else 'libvpx','-b:v','180k','-c:a','libopus','-b:a','48k',str(clip)],check=True)
root=Path('/run/radio4g-browser-pcm')
root.mkdir(mode=0o700)  # Fail if any previous owner exists; never remove its data.
fifo=root/'pcm'
worker=None
fd=-1
server=None
try:
    os.mkfifo(fifo,0o600); os.chown(fifo,0,490); os.chmod(fifo,0o620)
    fd=os.open(fifo,os.O_RDONLY|os.O_NONBLOCK)
    class Fixture(http.server.BaseHTTPRequestHandler):
        def do_GET(self):
            is_video=self.path=='/clip.webm'
            data=clip.read_bytes() if is_video else b'''<button style="position:absolute;left:0;top:0;width:400px;height:150px"
            onclick="v.play()">Play</button><video style="position:absolute;left:0;top:170px" id="v" src="/clip.webm" width="320" height="180"></video>'''
            self.send_response(200); self.send_header('Content-Type','video/webm' if is_video else 'text/html')
            self.send_header('Content-Length',str(len(data))); self.end_headers(); self.wfile.write(data)
        def log_message(self,*_): pass
    server=http.server.ThreadingHTTPServer(('127.0.0.1',0),Fixture)
    thread=threading.Thread(target=server.serve_forever); thread.start()
    worker=subprocess.Popen([args.launcher],stdin=subprocess.PIPE,stdout=subprocess.PIPE)
    def send(command):
        worker.stdin.write(json.dumps(command).encode()+b'\n'); worker.stdin.flush()
    def exact(n):
        data=b''; deadline=time.monotonic()+25
        while len(data)<n:
            assert time.monotonic()<deadline,'Bridge timeout'
            if select.select([worker.stdout],[],[],.1)[0]:
                part=os.read(worker.stdout.fileno(),n-len(data)); assert part,'Bridge exited'
                data+=part
        return data
    def frame():
        while True:
            header=exact(5); n=struct.unpack('<I',header[1:])[0]; assert 0<n<=4*1024*1024
            data=exact(n)
            assert b'Browser non disponibile' not in data
            if header[:1]==b'F':
                send({'command':'frame_ready'}); return
    frame()
    send({'command':'navigate','text':'http://127.0.0.1:%d/'%server.server_port})
    frame()
    time.sleep(1)
    send({'command':'touch','x':100,'y':70})
    start=time.monotonic(); total=nonzero=0
    frames=set(); pending=bytearray()
    while time.monotonic()-start<12:
        if select.select([fd],[],[],.05)[0]:
            data=os.read(fd,3840); total+=len(data); nonzero+=sum(x!=0 for x in data)
            time.sleep(.02)
        if select.select([worker.stdout],[],[],0)[0]:
            pending.extend(os.read(worker.stdout.fileno(),65536))
            while len(pending)>=5:
                n=struct.unpack('<I',pending[1:5])[0]; assert 0<n<=4*1024*1024
                if len(pending)<5+n: break
                if pending[0]==ord('F'):
                    import hashlib
                    frames.add(hashlib.sha256(pending[5:5+n]).digest())
                    send({'command':'frame_ready'})
                del pending[:5+n]
    print('ISOLATED_VIDEO_OBSERVED bytes=%d nonzero=%d distinct_frames=%d' % (total,nonzero,len(frames)),flush=True)
    assert total>192000 and nonzero>1000,(total,nonzero)
    assert len(frames)>=5,len(frames)
    worker.stdin.close(); assert worker.wait(timeout=10)==0
    print('PASS isolated UID490 Chromium video/Opus video+PCM: bytes=%d nonzero=%d distinct_frames=%d clean_exit=1'% (total,nonzero,len(frames)))
finally:
    if worker and worker.poll() is None: worker.kill(); worker.wait()
    if worker: worker.stdout.close()
    if server: server.shutdown(); server.server_close(); thread.join()
    if fd>=0: os.close(fd)
    if fifo.exists(): fifo.unlink()
    root.rmdir()
    media.cleanup()
