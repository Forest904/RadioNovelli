"""Offline real bridge + Chromium + player socket test with an ARM playback fixture."""
import argparse
import json
import os
from pathlib import Path
import select
import socket
import struct
import subprocess
import sys
import tempfile
import threading
import time
from http.server import BaseHTTPRequestHandler, ThreadingHTTPServer
from unittest.mock import patch

from video_player import serve


class Page(BaseHTTPRequestHandler):
    def do_GET(self):
        body = (b'<meta name="viewport" content="width=device-width"><style>'
                b'a{position:fixed;inset:0}</style><a href="https://www.youtube.com/'
                b'watch?v=jNQXAC9IVRw">Play</a>')
        self.send_response(200)
        self.send_header('Content-Type', 'text/html; charset=utf-8')
        self.send_header('Content-Length', str(len(body)))
        self.end_headers()
        self.wfile.write(body)

    def log_message(self, *args):
        pass


def run(chrome, root, clip):
    bridge_fd, broker_fd = socket.socketpair(type=socket.SOCK_SEQPACKET)
    evidence = tempfile.TemporaryDirectory()
    playback_log = Path(evidence.name) / 'playback.log'
    server = ThreadingHTTPServer(('127.0.0.1', 0), Page)
    thread = threading.Thread(target=server.serve_forever)
    broker = os.fork()
    if broker == 0:
        bridge_fd.close()
        spawn = subprocess.Popen

        def fixture(args, **kwargs):
            assert args[-1] == 'https://www.youtube.com/watch?v=jNQXAC9IVRw'
            # Only replace the media source and physical outputs. The broker
            # still owns the real ARM process group and handles Back itself.
            lib = root / 'usr/lib/arm-linux-gnueabihf'
            library_path = ':'.join(str(lib / d) for d in ('.', 'pulseaudio', 'blas', 'lapack'))
            with playback_log.open('wb') as log:
                kwargs.update(stdout=log, stderr=log)
                process = spawn(['qemu-arm', '-L', str(root), '-E', 'LD_LIBRARY_PATH=' + library_path,
                                 str(root / 'usr/bin/mpv'), '--no-config', '--vo=null', '--ao=null',
                                 '--no-ytdl', str(clip)], **kwargs)
            playback_log.with_suffix('.pid').write_text(str(process.pid))
            return process

        try:
            with patch('video_player.subprocess.Popen', side_effect=fixture):
                serve(broker_fd.detach())
        finally:
            os._exit(0)
    broker_fd.close()
    thread.start()
    try:
        with tempfile.TemporaryDirectory() as profile, subprocess.Popen([
                sys.executable, str(Path(__file__).with_name('bridge.py')), '--executable', chrome,
                '--runtime', profile], pass_fds=(bridge_fd.fileno(),),
                env={**os.environ, 'RADIO_BROWSER_PLAYER_FD': str(bridge_fd.fileno())},
                stdin=subprocess.PIPE, stdout=subprocess.PIPE, bufsize=0) as bridge:
            bridge_fd.close()

            def command(name, **fields):
                bridge.stdin.write(json.dumps(dict(command=name, **fields)).encode() + b'\n')

            def until(kind, predicate):
                deadline = time.monotonic() + 20

                def read(size):
                    data = bytearray()
                    while len(data) < size:
                        wait = max(0, deadline - time.monotonic())
                        if not select.select([bridge.stdout], [], [], wait)[0]:
                            raise TimeoutError(f'Waiting for {kind!r}')
                        part = os.read(bridge.stdout.fileno(), size-len(data))
                        if not part:
                            raise EOFError('bridge closed')
                        data.extend(part)
                    return bytes(data)

                while True:
                    packet, size = struct.unpack('<cI', read(5))
                    assert 0 < size <= 4*1024*1024
                    body = read(size)
                    if packet == b'F':
                        command('frame_ready')
                    if packet == kind and predicate(body):
                        return

            try:
                until(b'S', lambda b: b'Inserisci' in b)
                page = f'http://127.0.0.1:{server.server_port}/'
                command('navigate', text=page)
                until(b'U', lambda b: b.decode() == page)
                until(b'S', lambda b: b == b'Pronto')
                for _ in range(2):
                    command('touch', x=120, y=100)
                    until(b'V', lambda b: b == b'1')
                    deadline = time.monotonic() + 8
                    while not playback_log.exists() or b'AV: 00:00:01' not in playback_log.read_bytes():
                        if time.monotonic() >= deadline:
                            raise RuntimeError('ARM playback never advanced to one second')
                        time.sleep(.05)
                    pid = int(playback_log.with_suffix('.pid').read_text())
                    command('video_back')
                    until(b'V', lambda b: b == b'0')
                    until(b'S', lambda b: b == b'Pronto')
                    if Path(f'/proc/{pid}').exists():
                        raise RuntimeError('Player still running after Back')
                    playback_log.unlink()
                command('close')
                bridge.stdin.close()
                assert bridge.wait(timeout=5) == 0
            finally:
                if bridge.poll() is None:
                    bridge.kill()
    finally:
        bridge_fd.close()
        os.waitpid(broker, 0)
        server.shutdown()
        thread.join()
        server.server_close()
        evidence.cleanup()
    print('PASS: two touch / fullscreen handoffs / Back on the original page; bridge closed')


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--chromium', required=True)
    parser.add_argument('--player-root', type=Path, required=True)
    parser.add_argument('--clip', type=Path, required=True)
    args = parser.parse_args()
    run(args.chromium, args.player_root, args.clip)
