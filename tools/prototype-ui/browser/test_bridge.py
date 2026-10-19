"""Real Chromium worker smoke: private binary stream and orderly EOF cleanup."""
from bridge import jpeg_dimensions
import argparse
import json
import os
from pathlib import Path
import select
import struct
import subprocess
import tempfile
import time

parser = argparse.ArgumentParser(description=__doc__)
parser.add_argument('--executable', required=True)
parser.add_argument('--url')
parser.add_argument('--launcher', help='Host isolation test launcher, run instead of direct worker')
args = parser.parse_args()


def read_exact(pipe, size):
    result = bytearray()
    deadline = time.monotonic() + 20
    while len(result) < size:
        if time.monotonic() > deadline:
            raise TimeoutError('Worker packet timeout')
        if select.select([pipe], [], [], .1)[0]:
            data = os.read(pipe.fileno(), size - len(result))
            if not data:
                raise RuntimeError('Worker ended before expected packet')
            result.extend(data)
    return bytes(result)


with tempfile.TemporaryDirectory() as runtime:
    for iteration in range(2):
        command = [args.launcher] if args.launcher else ['/usr/bin/python3', str(Path(__file__).with_name('bridge.py')),
                                   '--executable', args.executable, '--runtime', runtime]
        worker = subprocess.Popen(command,
                                  stdin=subprocess.PIPE, stdout=subprocess.PIPE,
                                  stderr=None if args.url or os.environ.get('RADIO_BROWSER_TEST_DIAGNOSTICS') == '1'
                                  else subprocess.DEVNULL)
        try:
            ready = False
            for _ in range(20):
                header = read_exact(worker.stdout, 5)
                size = struct.unpack('<I', header[1:])[0]
                assert 0 < size <= 4 * 1024 * 1024
                data = read_exact(worker.stdout, size)
                if header[:1] == b'S':
                    assert b'non disponibile' not in data, data
                    ready |= b'Inserisci' in data
                if header[:1] == b'F':
                    worker.stdin.write(b'{"command":"frame_ready"}\n'); worker.stdin.flush()
                    assert jpeg_dimensions(data)[0] == 1024
                    assert jpeg_dimensions(data) == (1024, 480)
                    if ready:
                        break
            else:
                raise AssertionError('No initial browser frame')
            worker.stdin.write(json.dumps({'command': 'navigate', 'text': 'http://127.0.0.1:1/'}).encode() + b'\n')
            worker.stdin.flush()
            failed_page = False
            frames_after_error = 0
            for _ in range(40):
                header = read_exact(worker.stdout, 5)
                data = read_exact(worker.stdout, struct.unpack('<I', header[1:])[0])
                if header[:1] == b'S':
                    assert b'Browser non disponibile' not in data, data
                    failed_page |= b'Pagina non raggiungibile' in data
                    if failed_page:
                        assert data != b'Pronto', 'Error page incorrectly reported ready'
                if header[:1] == b'F':
                    worker.stdin.write(b'{"command":"frame_ready"}\n'); worker.stdin.flush()
                if failed_page and header[:1] == b'F':
                    frames_after_error += 1
                    if frames_after_error == 1:
                        break
            else:
                raise AssertionError('Unreachable page did not remain responsive with error status')
            if args.url:
                worker.stdin.write(json.dumps({'command': 'navigate', 'text': args.url}).encode() + b'\n')
                worker.stdin.flush()
                loaded = False
                for _ in range(30):
                    header = read_exact(worker.stdout, 5)
                    data = read_exact(worker.stdout, struct.unpack('<I', header[1:])[0])
                    if header[:1] == b'S':
                        print(data.decode(), flush=True)
                        assert b'non disponibile' not in data, data
                        loaded |= data == b'Pronto'
                    if header[:1] == b'F':
                        worker.stdin.write(b'{"command":"frame_ready"}\n'); worker.stdin.flush()
                    if loaded and header[:1] == b'F':
                        break
                else:
                    raise AssertionError('Fixture navigation did not finish')
            worker.stdin.write(json.dumps({'command': 'navigate', 'text': 'file:///etc/passwd'}).encode() + b'\n')
            worker.stdin.flush()
            for _ in range(20):
                header = read_exact(worker.stdout, 5)
                data = read_exact(worker.stdout, struct.unpack('<I', header[1:])[0])
                if header[:1] == b'S':
                    assert b'http' in data.lower(), data
                    break
            else:
                raise AssertionError('Forbidden URL not rejected')
            worker.stdin.close()
            assert worker.wait(timeout=8) == 0
            assert not list(Path(runtime).iterdir()), 'Profile remains after close'
        finally:
            if worker.poll() is None:
                worker.kill()
                worker.wait()
            worker.stdout.close()
    if not args.launcher:
        worker = subprocess.Popen(['/usr/bin/python3', str(Path(__file__).with_name('bridge.py')),
                                   '--executable', args.executable, '--runtime', runtime],
                                  stdin=subprocess.PIPE, stdout=subprocess.PIPE, stderr=subprocess.DEVNULL)
        try:
            worker.stdin.write(b'not-json\n')
            worker.stdin.flush()
            assert worker.wait(timeout=8) == 1, 'Malformed command must fail'
            assert not list(Path(runtime).iterdir()), 'Malformed-command profile remains'
        finally:
            if worker.poll() is None:
                worker.kill(); worker.wait()
            worker.stdin.close(); worker.stdout.close()
    print('PASS: real host bridge, two opens, JPEG packets, network error/recovery, forbidden URL, malformed command, EOF and profile cleanup')
