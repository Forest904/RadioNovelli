"""Exercise real fork/setsid/pipe ownership without modem or network access."""
import ctypes
import os
from pathlib import Path
import signal
import subprocess
import sys
import tempfile
import time

binary=str(Path(sys.argv[1]).resolve())
assert ctypes.CDLL(None).prctl(36,1,0,0,0)==0  # Adopt/reap detached test children.
def until(predicate):
    for _ in range(500):
        if predicate(): return
        time.sleep(.01)
    raise AssertionError('timeout')

for fault in ('normal','before-publish','after-write','after-publish','write-failure','owner-exists','exec-failure'):
    with tempfile.TemporaryDirectory(prefix='ppp-handshake-') as tmp:
        root=Path(tmp); marker=root/'executed'; owner=root/'pppd.owner'
        program=root/'fake-pppd'
        program.write_text('''#!/usr/bin/python3
import os,time,sys
from pathlib import Path
r=Path(os.environ['PPP_TEST_ROOT'])
pid,start=(r/'pppd.owner').read_text().split()
assert int(pid)==os.getpid()
assert {'noremoteip','novj','noipv6','usepeerdns'} <= set(sys.argv)
assert start==Path('/proc/self/stat').read_text().split()[21]
print('PIN=1234',file=sys.stderr,flush=True)
(r/'executed').write_text('ownership-before-exec')
time.sleep(20)
''')
        program.chmod(0o700)
        env=dict(os.environ,PPP_TEST_ROOT=tmp,PPP_TEST_PROGRAM=str(program),PPP_TEST_STOP=fault)
        if fault=='write-failure': (root/'pppd.owner.new').mkdir()
        if fault=='owner-exists': owner.write_text('99999 42\n')
        if fault=='exec-failure': env['PPP_TEST_PROGRAM']=str(root/'absent')
        with (root/'launcher.log').open('w') as log:
            parent=subprocess.Popen([binary,'/dev/ttyACM3'],env=env,stdout=log,stderr=log)
            try:
                if fault in ('before-publish','after-write','after-publish'):
                    until(lambda: Path(f'/proc/{parent.pid}/stat').read_text().split()[2]=='T')
                    assert owner.exists()==(fault=='after-publish')
                    assert not marker.exists()
                    parent.kill(); parent.wait(timeout=5)
                else:
                    rc=parent.wait(timeout=5)
                    if fault=='normal':
                        assert rc==0
                        until(marker.exists)
                        child=int(owner.read_text().split()[0]); os.kill(child,signal.SIGTERM)
                    elif fault=='exec-failure': assert rc==0  # failure occurs in the owned child
                    else: assert rc!=0
                # All children must exit promptly after EOF or explicit test stop.
                deadline=time.monotonic()+6
                while True:
                    try:
                        pid,_=os.waitpid(-1,os.WNOHANG)
                    except ChildProcessError: break
                    if not pid:
                        assert time.monotonic()<deadline, 'unowned child survived'
                        time.sleep(.01)
                if fault!='normal': assert not marker.exists(), 'bearer escaped gate'
                if fault=='owner-exists': assert owner.read_text()=='99999 42\n'
            finally:
                if parent.poll() is None: parent.kill(); parent.wait()
        text=(root/'launcher.log').read_text()
        assert '1234' not in text
        if fault=='exec-failure': assert 'CELLULAR_PPP_EXEC result=failed errno=2' in text
        print('PASS',fault)
