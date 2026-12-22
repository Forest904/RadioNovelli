"""Loopback touch-to-frame benchmark. Requires ffmpeg and the host headless shell."""
import argparse
from functools import partial
from http.server import SimpleHTTPRequestHandler, ThreadingHTTPServer
import json
from pathlib import Path
import select
import statistics
import struct
import subprocess
import tempfile
import threading
import time


def measure(bridge, chrome, url, profile):
    with subprocess.Popen(['python3', bridge, '--executable', chrome, '--runtime', profile],
                          stdin=subprocess.PIPE, stdout=subprocess.PIPE, bufsize=0) as process:
        def send(**command):
            process.stdin.write(json.dumps(command).encode() + b'\n')

        def read(size, deadline):
            data = bytearray()
            while len(data) < size:
                if not select.select([process.stdout], [], [], max(0, deadline-time.monotonic()))[0]:
                    raise TimeoutError('Frame deadline exceeded')
                chunk = process.stdout.read(size-len(data))
                if not chunk:
                    raise EOFError('Bridge closed')
                data.extend(chunk)
            return data

        def visible(channel):
            deadline = time.monotonic() + 20
            while True:
                kind, size = struct.unpack('<cI', read(5, deadline))
                data = read(size, deadline)
                received = time.monotonic()
                if kind != b'F':
                    continue
                send(command='frame_ready')
                if channel is None:
                    return received
                pixel = subprocess.check_output(['ffmpeg', '-v', 'error', '-i', 'pipe:0',
                    '-vf', 'crop=2:2:10:10', '-frames:v', '1', '-pix_fmt', 'rgb24',
                    '-f', 'rawvideo', 'pipe:1'], input=data)[:3]
                if pixel[channel] > 180 and pixel[(channel+1)%3] < 80:
                    return received

        try:
            visible(None)
            start = time.monotonic()
            send(command='navigate', text=url)
            first = visible(0)-start
            gestures = []
            for i in range(8):
                start = time.monotonic()
                send(command='touch', x=100, y=40)
                gestures.append(visible(1 if i%2 == 0 else 0)-start)
            return first, gestures
        finally:
            send(command='close')
            try:
                process.wait(timeout=5)
            except subprocess.TimeoutExpired:
                process.kill()


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--bridge', type=Path, default=Path(__file__).with_name('bridge.py'))
    parser.add_argument('--executable', required=True)
    parser.add_argument('--runs', type=int, default=5)
    args = parser.parse_args()
    with tempfile.TemporaryDirectory() as tmp:
        root = Path(tmp)
        server = ThreadingHTTPServer(('127.0.0.1', 0), partial(SimpleHTTPRequestHandler, directory=tmp))
        threading.Thread(target=server.serve_forever, daemon=True).start()
        try:
            for label, count in [('light', 4), ('heavy', 500)]:
                page = root / (label + '.html')
                page.write_text('''<style>body{margin:0}button{position:sticky;top:0;width:100%;height:80px;background:red}article{display:flex;height:90px}</style>
                    <button onclick="this.style.background=this.style.background==='lime'?'red':'lime';document.querySelector('main').append(document.querySelector('article').cloneNode(true))">Risultati</button><main>''' +
                    ''.join(f'<article><svg width="140" height="84"><rect width="140" height="84" fill="hsl({i%360} 70% 45%)"/></svg>Risultato {i}</article>' for i in range(count)) + '</main>')
                runs = [measure(args.bridge, args.executable,
                    f'http://127.0.0.1:{server.server_port}/{page.name}', root / 'profile') for _ in range(args.runs)]
                taps = [t*1000 for _, sample in runs for t in sample]
                print(json.dumps(dict(page=label, runs=len(runs), first_ms=statistics.median(r[0] for r in runs)*1000,
                    tap_p95_ms=statistics.quantiles(taps,n=100,method='inclusive')[94], taps_ms=taps)), flush=True)
        finally:
            server.shutdown()
            server.server_close()
