#!/usr/bin/env python3
"""Build and verify real PTY session isolation, offline; new output required.

Run normally first, then run --privileged as root on the same output to
exercise the target-relevant CAP_SYS_ADMIN bypass. Never accesses UART/GPIO
hardware: test drivers accept /dev/pts only. FAIL results are retained.
"""
import argparse
import hashlib
import json
import os
from pathlib import Path
import subprocess
import sys

ROOT=Path(__file__).resolve().parents[3]
APP=ROOT/'app'
DAB=Path(__file__).parent


def main():
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument('output',type=Path)
    parser.add_argument('--privileged',action='store_true')
    args=parser.parse_args(); out=args.output.resolve()
    assert Path(os.environ['RADIONOVELLI_BUILD_ROOT']).resolve() in out.parents
    if args.privileged:
        assert os.geteuid()==0
        report=json.loads((out/'report.json').read_text())
        assert report['status']=='UNPRIVILEGED_PASS'
        for name,h in report['sources'].items():
            assert hashlib.sha256((ROOT/name).read_bytes()).hexdigest()==h,name
    else:
        assert os.geteuid()!=0
        out.mkdir(parents=True,exist_ok=False)
        report={'status':'INCOMPLETE','synthetic_only':True,'live_cause_proven':False,'steps':{}}
        paths=[*APP.glob('src/platform/**/*.h'),*APP.glob('src/services/**/*.h'),*APP.glob('src/core/**/*.h'),
               *[APP/n for n in ('src/platform/tuner/t4b_uart.c','src/platform/tuner/fm_scan.c','src/platform/tuner/fm_linux.c',
                                'src/platform/tuner/fm_board.c','src/services/radio/fm_sequence.c','src/services/protocols/t4b_frame.c',
                                'src/services/protocols/t4b_transaction.c','src/services/radio/fm_rds.c')],
               Path(__file__),DAB/'test-session-ownership.c',DAB/'test-session-worker.c',
               DAB/'test-concurrent-workers.py']
        report['sources']={str(p.relative_to(ROOT)):hashlib.sha256(p.read_bytes()).hexdigest() for p in paths}
        for p in paths:
            dest=out/'sources'/p.relative_to(ROOT); dest.parent.mkdir(parents=True,exist_ok=True)
            dest.write_bytes(p.read_bytes())
        report['revision']=subprocess.check_output(['git','rev-parse','HEAD'],cwd=ROOT,text=True).strip()
    def save(): (out/'report.json').write_text(json.dumps(report,indent=2)+'\n')
    def run(label,command,timeout=45):
        r=subprocess.run(list(map(str,command)),cwd=ROOT,capture_output=True,text=True,timeout=timeout)
        (out/(label+'.log')).write_text(r.stdout+r.stderr)
        report['steps'][label]={'exit':r.returncode,'command':list(map(str,command))}
        save()
        return r.returncode==0
    save()
    okay=True
    for label,compiler,flags,runner in (
        ('host','gcc',[],[]),
        ('sanitizer','gcc',['-fsanitize=address,undefined','-fno-omit-frame-pointer','-no-pie'],[]),
        ('arm','arm-linux-gnueabihf-gcc',['-static'],['qemu-arm'])):
        binary=out/('ownership-'+label); worker=out/('worker-'+label)
        if not args.privileged:
            common=[APP/n for n in ('src/platform/tuner/t4b_uart.c','src/platform/tuner/fm_scan.c','src/services/protocols/t4b_frame.c',
                                    'src/services/protocols/t4b_transaction.c','src/services/radio/fm_rds.c')]
            for kind,target,test,wraps in (
                ('ownership',binary,'test-session-ownership.c',['open','tcgetattr','t4b_uart_open','t4b_uart_acquire']),
                ('worker',worker,'test-session-worker.c',['t4b_uart_open'])):
                extra=[APP/n for n in ('src/platform/tuner/fm_linux.c','src/platform/tuner/fm_board.c','src/services/radio/fm_sequence.c')] if kind=='ownership' else []
                command=[compiler,'-std=c11','-O2','-g','-Wall','-Wextra','-Werror','-I'+str(APP),
                         *flags,DAB/test,*common,*extra,'-pthread','-lutil',
                         *['-Wl,--wrap='+w for w in wraps],'-o',target]
                if not run('build-'+kind+'-'+label,command): return 1
            for case in ('race','denied-worker','denied-player','player-release',
                         'cancel-reserved','configure-failure','late-session'):
                okay=run(label+'-'+case,[*runner,binary,case]) and okay
        else:
            okay=run(label+'-privileged', [*runner,binary,'privileged']) and okay
            okay=run(label+'-crash', [*runner,binary,'crash']) and okay
            for case in ('clean','contended'):
                for repeat in range(2 if case=='contended' else 1):
                    name=f'{label}-{case}-{repeat}'
                    okay=run(name,['python3',DAB/'test-concurrent-workers.py',worker,out/name,case,*runner]) and okay
    report['status']=('PASS' if args.privileged else 'UNPRIVILEGED_PASS') if okay else 'FAIL'
    save(); print(json.dumps({'status':report['status'],'report':str(out/'report.json')}))
    return not okay


if __name__=='__main__': sys.exit(main())
