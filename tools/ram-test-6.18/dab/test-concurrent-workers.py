#!/usr/bin/env python3
"""Two real scanner processes, one PTY, independently encoded peer.

The peer finds one service at AutoSearch+2s unless an actual Stop arrives
before completion. GPIO calls in the C driver do NOT alter the peer state.
Run as root with CAP_SYS_ADMIN to reproduce the target's TIOCEXCL bypass.
Exit 1 means the ownership invariant failed, not an RF observation.
"""
import json
import os
from pathlib import Path
import pty
import re
import select
import signal
import subprocess
import sys
import time


def main():
    binary=Path(sys.argv[1]).resolve()
    out=Path(sys.argv[2]).resolve(); out.mkdir(parents=True,exist_ok=False)
    interfere=sys.argv[3]=='contended'
    runner=sys.argv[4:]
    assert os.geteuid()==0
    caps=int(re.search(r'^CapEff:\s*([0-9a-f]+)',Path('/proc/self/status').read_text(),re.M)[1],16)
    assert caps & (1<<21), 'CAP_SYS_ADMIN needed for this control'
    master,slave=pty.openpty()
    env=dict(os.environ,DAB_SESSION_PTY=os.ttyname(slave))
    logs=[]; processes=[]; events=[]
    began=time.monotonic(); scan_at=None; stop_at=None
    started=False; signalled=False
    foreign_stop=False
    def event(kind,**data):
        events.append(dict(ms=round((time.monotonic()-began)*1000,3),kind=kind,**data))
    def launch(name):
        log=(out/(name+'.log')).open('w'); logs.append(log)
        p=subprocess.Popen([*runner,str(binary)],env=env,stdout=log,stderr=log)
        processes.append(p); event('launch',name=name,pid=p.pid)
        return p
    def frame(kind,opcode,serial,data=b''):
        return bytes((254,kind,opcode,serial))+len(data).to_bytes(2,'big')+data+bytes((253,))
    primary=launch('primary'); other=None; buf=b''
    try:
        while primary.poll() is None or (other is not None and other.poll() is None):
            assert time.monotonic()-began < 19
            if started and interfere and other is None and 'DAB_RF_STATE status=1 ' in (out/'primary.log').read_text():
                other=launch('contender')
            if other is not None and not signalled and other.poll() is None:
                if 'SESSION_OPEN okay=1' in (out/'contender.log').read_text():
                    other.send_signal(signal.SIGUSR1); signalled=True; event('cancel-contender')
            if not select.select([master],[],[],0.002)[0]: continue
            buf+=os.read(master,4096)
            while len(buf)>=7:
                assert buf[0]==254
                n=int.from_bytes(buf[4:6],'big')+7
                if len(buf)<n: break
                q,buf=buf[:n],buf[n:]; assert q[-1]==253
                kind,op,serial=q[1:4]; data=q[6:-1]
                event('tx',hex=q.hex())
                now=time.monotonic()
                complete=scan_at is not None and now>=scan_at+2 and not foreign_stop
                answer=frame(0,1,serial)
                if (kind,op)==(0,1): assert data==b'\0' and scan_at is None
                elif (kind,op)==(0,0): assert data==b''
                elif (kind,op)==(0,2): answer=frame(0,2,serial,bytes((0,0,8,10)))
                elif (kind,op)==(1,0x22): assert data==b'\x02'
                elif (kind,op)==(1,4):
                    assert data==b'\x00\x28' and scan_at is None
                    scan_at=now; event('model-start',positive_after_ms=2000)
                elif (kind,op)==(1,0x10):
                    assert scan_at is not None
                    state=3 if complete or foreign_stop else 1
                    answer=frame(1,0x10,serial,bytes((state,0,0)))
                    started=True
                elif (kind,op)==(1,2):
                    if serial==0:
                        assert other is not None and now<scan_at+2
                        foreign_stop=True; stop_at=now; event('foreign-stop')
                    else: event('primary-stop')
                elif (kind,op)==(1,0x13):
                    answer=frame(1,op,serial,int(complete).to_bytes(4,'big'))
                    event('model-total',value=int(complete))
                elif (kind,op)==(1,0x49):
                    assert complete and data==b'\0'*4
                    answer=frame(1,op,serial,bytes.fromhex('0001000052015111'))
                elif kind==1 and op in (0x2d,0x41):
                    assert complete and data==b'\0'*5
                    answer=frame(1,op,serial,'Service\0'.encode('utf-16-be'))
                else: raise AssertionError(q.hex())
                assert os.write(master,answer)==len(answer)
                event('rx',hex=answer.hex())
        for p in processes: assert p.wait()==0
        assert (other is not None)==interfere, 'contention case must actually launch a contender'
        result=re.search(r'SESSION_RESULT complete=(\d) failed=(\d) count=(\d+) cancelled=(\d) writes=(\d+)',(out/'primary.log').read_text())
        assert result
        complete,failed,count,cancel,writes=map(int,result.groups())
        invariant=complete==1 and failed==0 and count==1 and cancel==0 and not foreign_stop
        if other is not None:
            text=(out/'contender.log').read_text()
            contender=re.search(r'SESSION_RESULT complete=(\d) failed=(\d) count=(\d+) cancelled=(\d) writes=(\d+)',text)
            assert contender
            if invariant:
                assert 'SESSION_OPEN okay=0' in text and int(contender[5])==0
            else:
                assert 'SESSION_OPEN okay=1' in text and signalled and foreign_stop
                assert complete and not failed and count==0 # fresh zero, not a timeout
        report={'status':'PASS' if invariant else 'FAIL','synthetic_only':True,'live_cause_proven':False,
                'primary':{'complete':complete,'failed':failed,'count':count},
                'foreign_stop':foreign_stop,'uid':os.geteuid(),'cap_eff':hex(caps),
                'foreign_stop_after_search_ms':round((stop_at-scan_at)*1000,3) if stop_at else None}
        (out/'report.json').write_text(json.dumps(report,indent=2)+'\n')
        print(json.dumps(report)); return not invariant
    finally:
        for p in processes:
            if p.poll() is None: p.kill(); p.wait()
        for log in logs: log.close()
        os.close(master); os.close(slave)
        (out/'wire.json').write_text(json.dumps(events,indent=2)+'\n')


if __name__=='__main__': sys.exit(main())
