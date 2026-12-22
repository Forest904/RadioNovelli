"""Offline bridge comparison: consent, dynamic feed, scrolling and A/V playback."""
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


PAGE = b"""<!DOCTYPE html><meta charset=utf-8>
<style>body{margin:0}.card{display:inline-block;width:225px;height:160px;background:#ddd}
dialog{position:fixed;inset:0;width:100%;height:100%;max-width:none;max-height:none;
margin:0;border:0;padding:0}button{width:260px;height:110px}</style>
<button id=play>Riproduci video</button><br>
<video width=320 height=180 src=/clip.webm preload=none></video><main></main>
<dialog><button id=accept>Accetta</button><button id=reject>Rifiuta</button></dialog>
<script>
const report=s=>fetch('/event/'+s);
const feed=document.querySelector('main'), modal=document.querySelector('dialog');
const video=document.querySelector('video');
for(let i=0;i<3000;i++){let card=document.createElement('article');card.className='card';
card.textContent='Video '+i;feed.append(card)}
modal.showModal(); requestAnimationFrame(()=>requestAnimationFrame(()=>report('ready-'+innerHeight)));
for(const b of modal.querySelectorAll('button')) b.onclick=()=>{modal.close();report(b.id)};
document.onscroll=()=>{if(scrollY>0)report('scroll')};
document.querySelector('#play').onclick=()=>video.play().catch(e=>report(e.name));
video.ontimeupdate=()=>{if(video.currentTime>=1){report('played');video.ontimeupdate=null}};
</script>"""


def tree_pss_kib(pid):
    pending = [pid]
    total = 0
    while pending:
        proc = Path('/proc')/str(pending.pop())
        try:
            for task in (proc/'task').iterdir():
                pending.extend((task/'children').read_text().split())
            for line in (proc/'smaps_rollup').read_text().splitlines():
                if line.startswith('Pss:'):
                    total += int(line.split()[1])
                    break
        except ProcessLookupError:
            continue
        except FileNotFoundError:
            continue
    return total


def measure(bridge, executable, clip, choice):
    events = {}

    class Handler(http.server.BaseHTTPRequestHandler):
        def do_GET(self):
            if self.path.startswith('/event/'):
                events.setdefault(self.path[7:], time.monotonic())
                self.send_response(204)
                self.end_headers()
                return
            media = self.path == '/clip.webm'
            body = clip if media else PAGE
            self.send_response(200)
            self.send_header('Content-Type', 'video/webm' if media else 'text/html')
            self.send_header('Content-Length', str(len(body)))
            self.end_headers()
            self.wfile.write(body)

        def log_message(self, *_):
            pass

    with http.server.ThreadingHTTPServer(('127.0.0.1', 0), Handler) as server, tempfile.TemporaryDirectory() as runtime:
        threading.Thread(target=server.serve_forever, daemon=True).start()
        started = time.monotonic()
        worker = subprocess.Popen(['/usr/bin/python3', bridge, '--executable', executable, '--runtime', runtime],
                                  stdin=subprocess.PIPE, stdout=subprocess.PIPE)
        buffer = bytearray()
        frames = 0
        peak_pss = 0
        next_sample = started
        def send(command, **params):
            worker.stdin.write(json.dumps(dict(command=command, **params)).encode()+b'\n')
            worker.stdin.flush()

        def until(check):
            nonlocal frames, peak_pss, next_sample
            deadline = time.monotonic()+30
            while not check():
                if time.monotonic() >= next_sample:
                    peak_pss=max(peak_pss,tree_pss_kib(worker.pid))
                    next_sample=time.monotonic()+.1
                if time.monotonic() >= deadline:
                    raise TimeoutError(f'events={list(events)} frames={frames}')
                if not select.select([worker.stdout], [], [], .02)[0]:
                    continue
                chunk = os.read(worker.stdout.fileno(), 65536)
                if not chunk:
                    raise RuntimeError('Bridge closed during interaction')
                buffer.extend(chunk)
                while len(buffer)>=5:
                    size = struct.unpack_from('<I', buffer, 1)[0]
                    if len(buffer)<5+size:
                        break
                    if buffer[0]==ord('F'):
                        frames += 1
                        send('frame_ready')
                    del buffer[:5+size]
        try:
            until(lambda: frames>0)
            nav = time.monotonic()
            send('navigate', text=f'http://127.0.0.1:{server.server_port}/')
            until(lambda: 'ready-480' in events)
            touch = time.monotonic()
            send('touch', x=120 if choice=='accept' else 380, y=50)
            until(lambda: choice in events)
            send('touch', x=100, y=65)
            until(lambda: 'played' in events)
            scroll = time.monotonic()
            send('scroll', delta=400)
            until(lambda: 'scroll' in events)
            send('close')
            assert worker.wait(timeout=4)==0 and not list(Path(runtime).iterdir())
            return dict(choice=choice, bridge_home_ms=round(1000*(nav-started)),
                        consent_ready_ms=round(1000*(events['ready-480']-nav)),
                        touch_ms=round(1000*(events[choice]-touch)),
                        scroll_ms=round(1000*(events['scroll']-scroll)), peak_tree_pss_kib=peak_pss)
        finally:
            if worker.poll() is None:
                worker.stdin.close()
                worker.wait(timeout=5)
            server.shutdown()


if __name__=='__main__':
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--bridge', type=Path, default=Path(__file__).with_name('bridge.py'))
    parser.add_argument('--executable', required=True)
    parser.add_argument('--cycles', type=int, default=10)
    args=parser.parse_args()
    clip=subprocess.check_output(['ffmpeg','-nostdin','-loglevel','error','-f','lavfi','-i',
        'testsrc2=size=320x180:rate=15','-f','lavfi','-i','sine=frequency=440','-t','2',
        '-c:v','libvpx','-c:a','libopus','-f','webm','pipe:1'])
    for cycle in range(args.cycles):
        print(json.dumps(measure(args.bridge,args.executable,clip,('accept','reject')[cycle%2])),flush=True)
