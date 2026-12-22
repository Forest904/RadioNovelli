"""Real client against a slow gallery server; no camera or persisted photos."""
import ctypes as c
import os
from pathlib import Path
import socket
import struct
import subprocess
import sys
import tempfile
import threading
import time

# Share the wire declarations without executing the service test.
declarations = Path(__file__).with_name('offline-test.py').read_text().split('binary =')[0]
exec(declarations)
with tempfile.TemporaryDirectory(prefix='camera-client-preview-') as tmp:
    path = str(Path(tmp)/'socket')
    server = socket.socket(socket.AF_UNIX)
    server.bind(path)
    server.listen(4)
    server.settimeout(.1)
    done = threading.Event()
    errors = []
    seen = []
    def serve():
        state = 3
        try:
            while not done.is_set():
                try:
                    peer, _ = server.accept()
                except socket.timeout:
                    continue
                with peer:
                    data = b''
                    while len(data)<16:
                        data += peer.recv(16-len(data))
                    _, op, ident, request = struct.unpack('4I', data)
                    seen.append(op)
                    if op == 7: state = 7
                    if op == 8: state = 3
                    snapshot = Snapshot(protocol=0x43414d31, state=state, safe=state!=7, count=26)
                    for i in range(26): snapshot.records[i].id=i+1
                    if op == 5:
                        assert state != 7, 'gallery RPC starves preview lease'
                        time.sleep(.16)
                    peer.sendall(bytes(snapshot))
                    if op == 5: peer.sendall(struct.pack('I',614400)+bytes(614400))
                    if op == 9:
                        pixels = struct.pack('320H',*range(320))*240
                        peer.sendall(struct.pack('2I',153604,1)+pixels)
        except Exception as error:
            errors.append(error)
    thread=threading.Thread(target=serve); thread.start()
    try:
        subprocess.run([sys.argv[1],'preview'],env=dict(os.environ,CAM_TEST_SOCKET=path),check=True,timeout=8)
    finally:
        done.set(); thread.join(timeout=3); server.close()
    assert not errors, errors
    assert 7 in seen and 9 in seen and 8 in seen, seen
print('PASS: 26-photo slow gallery, first frame priority, mirror and page exit')
