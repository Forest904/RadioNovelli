"""Run with runtime ARM Python under qemu-arm; no Chromium/sandbox claim."""
import ctypes
import fcntl
import json
from pathlib import Path
import select
import socket
import ssl
import struct
import sys
import threading

root = Path(sys.argv[1])
assert sys.version_info[:2] == (3, 13)
assert struct.calcsize('P') == 4
assert ctypes.CDLL(None).getpid() > 0
assert socket.inet_aton('127.0.0.1') == b'\x7f\0\0\1'
assert select.select([], [], [], 0) == ([], [], [])
context = ssl.create_default_context(cafile=str(root / 'etc/ssl/certs/ca-certificates.crt'))
assert len(context.get_ca_certs()) > 100
event = threading.Event()
thread = threading.Thread(target=event.set)
thread.start()
thread.join(timeout=5)
assert event.is_set()
print(json.dumps({'result': 'PASS', 'python': sys.version, 'pointer_bits': 32,
                  'openssl': ssl.OPENSSL_VERSION, 'public_ca_count': len(context.get_ca_certs()),
                  'scope': 'ARM user-mode emulation, not browser or target kernel qualification'}))
