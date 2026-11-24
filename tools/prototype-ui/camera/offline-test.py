"""Exercise the real service with an isolated fake camera, never device nodes."""
import ctypes as c
import os
from pathlib import Path
import socket
import struct
import subprocess
import sys
import tempfile
import time

class Record(c.Structure):
    _fields_ = [(x, c.c_uint32) for x in ('id', 'pattern', 'bytes', 'width', 'height')] + [
        ('monotonic_ms', c.c_uint64), ('hash', c.c_char*65), ('first_hash', c.c_char*65),
        ('controls', c.c_char*4096), ('time', c.c_char*64), ('build', c.c_char*64)]

class Snapshot(c.Structure):
    _fields_ = [(x, c.c_uint32) for x in ('protocol', 'revision', 'state', 'request', 'completed',
        'count', 'used', 'corrupt', 'persistent', 'selected', 'safe', 'error')] + [
        ('message', c.c_char*160), ('records', Record*128)]

binary = str(Path(sys.argv[1]).resolve())
with tempfile.TemporaryDirectory(prefix='camera-contract-') as tmp:
    base = Path(tmp)
    state = base/'state'; state.mkdir()
    root = base/'gallery'
    helper = base/'hardware'
    helper.write_text('''#!/bin/sh
set -eu
case "$1" in
capture)
  [ ! -e "$CAM_TEST_STATE/final" ]
  touch "$CAM_TEST_STATE/bind"
  if [ -e "$CAM_TEST_STATE/slow" ]; then sleep 60; fi
  python3 -c 'import os; from pathlib import Path; p=Path(os.environ["CAM_TEST_STATE"]); b=bytes([128,16,128,235])*153600; (p/"first.uyvy").write_bytes(b); (p/"last.uyvy").write_bytes(b)'
  ;;
preview)
  touch "$CAM_TEST_STATE/bind"
  [ ! -e "$CAM_TEST_STATE/preview-fail" ] || exit 9
  sleep .3
  if [ -e "$CAM_TEST_STATE/slow-preview" ]; then sleep 10; fi
  touch "$CAM_TEST_STATE/preview.stream"
  if [ ! -e "$CAM_TEST_STATE/no-frame" ]; then
    python3 -c 'import os,struct; from pathlib import Path; p=Path(os.environ["CAM_TEST_STATE"]); (p/"preview.rgb").write_bytes(struct.pack("I",1)+bytes(153600))'
  fi
  while [ ! -e "$CAM_TEST_STATE/preview.stop" ]; do
    if [ -e "$CAM_TEST_STATE/preview.shot" ]; then
      if [ -e "$CAM_TEST_STATE/hold-shot" ]; then sleep .05; continue; fi
      if [ -e "$CAM_TEST_STATE/missing-shot" ]; then break; fi
      python3 -c 'import os; from pathlib import Path; p=Path(os.environ["CAM_TEST_STATE"]); b=bytes([128,16,128,235])*153600; (p/"first.uyvy").write_bytes(b); (p/"last.uyvy").write_bytes(b)'
      echo capture_source=preview > "$CAM_TEST_STATE/controls"
      touch "$CAM_TEST_STATE/preview.captured"
      break
    fi
    sleep .05
  done
  rm -f "$CAM_TEST_STATE/preview.rgb" "$CAM_TEST_STATE/preview.stop"
  ;;
finish) touch "$CAM_TEST_STATE/final";;
idle) :;;
esac
''')
    helper.chmod(0o700)
    env = dict(os.environ, CAM_TEST_SOCKET=str(base/'socket'), CAM_TEST_STATE=str(state),
        CAM_TEST_ROOT=str(root), CAM_TEST_HELPER=str(helper))
    def start():
        proc = subprocess.Popen([binary, '--ram'], env=env)
        for _ in range(100):
            if (base/'socket').exists(): return proc
            assert proc.poll() is None
            time.sleep(.02)
        raise AssertionError('service start timeout')
    def receive(sock, n):
        data=b''
        while len(data)<n:
            part=sock.recv(n-len(data)); assert part
            data+=part
        return data
    def rpc(op=0, id=0):
        with socket.socket(socket.AF_UNIX) as sock:
            sock.settimeout(3); sock.connect(env['CAM_TEST_SOCKET'])
            sock.sendall(struct.pack('4I', 0x43414d31, op, id, 1))
            value=Snapshot.from_buffer_copy(receive(sock,c.sizeof(Snapshot)))
            assert value.protocol==0x43414d31
            if op in (5,9):
                size=struct.unpack('I',receive(sock,4))[0]
                return value,receive(sock,size)
            return value
    def wait(predicate, seconds=8):
        end=time.monotonic()+seconds
        while time.monotonic()<end:
            value=rpc()
            if predicate(value): return value
            time.sleep(.05)
        raise AssertionError(bytes(value.message))
    proc=start()
    try:
        assert rpc().state==0 and not (state/'bind').exists()
        rpc(7)
        wait(lambda x:x.state==7)
        for _ in range(30):
            s,frame=rpc(9)
            if frame: break
            time.sleep(.05)
        assert len(frame)==153604 and struct.unpack('I',frame[:4])[0]==1
        rpc(8)
        wait(lambda x:x.state==3 and x.safe)
        rpc(7)
        wait(lambda x:x.state==7)
        for i in range(3):
            rpc(1 if i%2==0 else 2)
            s=wait(lambda x: x.count==i+1 and x.state==3)
            assert s.safe and s.completed==i+1
            if i==0: assert b"live frame" in s.records[0].build
        if len(sys.argv)>2:
            subprocess.run([sys.argv[2]],env=env,check=True,timeout=30)
            assert not (state/'final').exists()
        s,pixels=rpc(5,1)
        assert len(pixels)==614400
        assert pixels[:4]==b'\0\0\xff\xff', pixels[:4]
        rpc(6,2); wait(lambda x:x.count==2 and x.state==3)
        raw=root/'00000001/raw.uyvy'
        raw.write_bytes(b'broken')
        rpc(6,3)
        wait(lambda x:x.count==0 and x.corrupt==1 and x.state==3)
        (state/'slow').touch(); rpc(1); time.sleep(.15); rpc(3)
        s=wait(lambda x:x.state==4 and x.safe)
        rpc(1); assert rpc().state==4
        assert (state/'final').exists()
    finally:
        proc.terminate(); proc.wait(timeout=8)
    proc=start()
    try:
        assert rpc().state==4, 'restart must never bind again'
        rpc(1); assert rpc().state==4
    finally:
        proc.terminate(); proc.wait(timeout=8)
    # A fresh fake boot for the deadline gate; no real hardware is accessed.
    (state/'bind').unlink(); (state/'final').unlink()
    proc=start()
    try:
        rpc(1)
        s=wait(lambda x:x.state==4 and x.safe,seconds=35)
        assert s.error and (state/'final').exists()
    finally:
        proc.terminate(); proc.wait(timeout=8)
    # Independent fake boots discriminate helper failure and both watchdogs.
    for scenario in ('early-stop','preview-fail','client-lease','no-frame'):
        for name in ('bind','final','preview.stop','preview.rgb','preview.stream','preview-fail','no-frame'):
            (state/name).unlink(missing_ok=True)
        if scenario in ('preview-fail','no-frame'): (state/scenario).touch()
        proc=start()
        try:
            rpc(7)
            if scenario=='early-stop':
                rpc(8)
                wait(lambda x:x.state==3 and x.safe)
                assert not (state/'final').exists(), 'page exit must keep the single bind'
                rpc(4); wait(lambda x:x.state==5 and x.safe)
            elif scenario=='no-frame':
                until=time.monotonic()+12
                while time.monotonic()<until:
                    value,_=rpc(9)
                    if value.state==4 and value.safe: break
                    time.sleep(.1)
                assert value.state==4 and value.safe and value.error
            else:
                wait(lambda x:x.state==4 and x.safe)
            if scenario!='early-stop':
                assert (state/'final').exists()
                rpc(7); assert rpc().state==4, 'no retry after fatal preview error'
        finally:
            proc.terminate(); proc.wait(timeout=8)
    # The previous pair of RAW files can still be in RAM. A stopped worker or
    # a missing completion marker must never publish that pair as a new photo.
    for command in (3,4,None):
        for name in ('bind','final','hold-shot','missing-shot','no-frame'):
            (state/name).unlink(missing_ok=True)
        (state/('missing-shot' if command is None else 'hold-shot')).touch()
        proc=start()
        try:
            initial=rpc()
            rpc(7)
            assert rpc(1).state==1
            if command is not None: rpc(command)
            s=wait(lambda x:x.safe and x.state in (4,5))
            assert s.count==initial.count and s.completed==initial.completed
            if command is None: assert s.error and s.state==4
        finally:
            proc.terminate(); proc.wait(timeout=8)
    # Graph setup can take almost ten seconds live. Frame deadline starts at STREAMON.
    for name in ('bind','final','preview.stop','preview.rgb','preview.stream','preview-fail','no-frame'):
        (state/name).unlink(missing_ok=True)
    (state/'slow-preview').touch()
    proc=start()
    try:
        rpc(7)
        until=time.monotonic()+12
        while time.monotonic()<until:
            value,frame=rpc(9)
            if frame: break
            assert value.state==7
            time.sleep(.1)
        assert len(frame)==153604 and not (state/'final').exists()
        rpc(8); wait(lambda x:x.state==3 and x.safe)
        rpc(4); wait(lambda x:x.state==5 and x.safe)
    finally:
        proc.terminate(); proc.wait(timeout=8)
print('PASS: service preview/start/stop, capture handoff, repeated requests, RGB565, deletion, corruption, cancel, final cleanup and restart lockout')
