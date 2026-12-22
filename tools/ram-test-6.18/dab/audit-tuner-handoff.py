#!/usr/bin/env python3
"""Real scanner/player/UART handoffs on PTYs; no radio or board access."""
import argparse
import concurrent.futures
import hashlib
import json
import os
from pathlib import Path
import subprocess
import traceback

ROOT=Path(__file__).resolve().parents[3]
APP=ROOT/'app'
def main():
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument('output',type=Path)
    args=parser.parse_args();out=args.output.resolve()
    assert Path(os.environ['RADIONOVELLI_BUILD_ROOT']).resolve() in out.parents
    out.mkdir(parents=True,exist_ok=False)
    paths=['tests/integration/fm_scan_pty_test.c','src/platform/tuner/fm_scan.c','src/platform/audio/linux_audio.c',
           'src/platform/tuner/fm_linux.c','src/platform/tuner/fm_board.c','src/services/radio/fm_sequence.c',
           'src/services/radio/fm_rds.c','src/services/simulation/mock_audio.c','src/services/simulation/mock_catalog.c',
           'src/platform/tuner/t4b_uart.c','src/services/protocols/t4b_transaction.c','src/services/protocols/t4b_frame.c',
           'src/core/player/player.c','src/core/resources/resources.c']
    sources=[APP/p for p in paths]
    snapshot=[*sources,*APP.glob('src/platform/**/*.h'),*APP.glob('src/core/**/*.h'),*APP.glob('src/services/**/*.h'),Path(__file__)]
    report={'status':'INCOMPLETE','offline_only':True,'steps':{},'sources':{}}
    for p in snapshot:
        name=p.relative_to(ROOT);target=out/'sources'/name
        target.parent.mkdir(parents=True,exist_ok=True);target.write_bytes(p.read_bytes())
        report['sources'][str(name)]=hashlib.sha256(p.read_bytes()).hexdigest()
    def save(): (out/'report.json').write_text(json.dumps(report,indent=2)+'\n')
    save()
    for label,cc,flags,runner in [('host','gcc',[],[]),
        ('sanitizer','gcc',['-fsanitize=address,undefined','-fno-omit-frame-pointer','-no-pie'],[]),
        ('arm','arm-linux-gnueabihf-gcc',['-static'],['qemu-arm'])]:
        binary=out/label
        cmd=[cc,'-std=c11','-O2','-g','-Wall','-Wextra','-Werror','-I'+str(APP),*flags,
             *map(str,sources),'-pthread','-lutil',
             *['-Wl,--wrap='+n for n in ('t4b_uart_open','t4b_uart_acquire','pthread_create')],'-o',str(binary)]
        p=subprocess.run(cmd,capture_output=True,text=True)
        (out/(label+'-build.log')).write_text(p.stdout+p.stderr)
        report['steps'][label+'-build']={'command':cmd,'status':'PASS' if p.returncode==0 else 'FAIL'};save()
        if p.returncode:return 1
        def run(case):
            try:
                directory=out/(label+'-'+case);directory.mkdir()
                env=dict(os.environ,RADIO_DAB_TRACE_DIR=str(directory))
                p=subprocess.run([*runner,str(binary),case],capture_output=True,text=True,env=env,timeout=90)
                text=p.stdout+p.stderr;(directory/'process.log').write_text(text)
                assert p.returncode==0,(p.returncode,text[-2000:])
                files=list(directory.glob('radio4g-player-trace-*.log'))
                assert files
                traces='\n'.join(f.read_text() for f in files)
                for event in ('PLAYER_REQUEST','TUNER_ACQUIRE_BEGIN','GPIO_REQUEST','GPIO_READBACK',
                              'TX_WRITE','RX_READ','PLAYER_STOP','PLAYER_RELEASE'):
                    assert 'kind='+event in traces,event
                assert 'dropped=0' in traces
                assert 'TUNER_PLAYER_SESSION' in text and 'TUNER_LEASE_DENIED' in text
                assert 'TUNER_PLAYER_STOP_REQUEST' in text
                assert 'kind=PLAYER_STOP a=1' in traces # pending UART at switch
                if case!='cleanup-fault':
                    assert 'data=fe0148' in traces # actual DAB quality command
                if case=='cleanup-fault':
                    assert 'kind=GPIO_REQUEST_FAILED' in traces
                    assert 'event=3' in text # uncertain lease, no forced grant
                if case=='rds-scan':
                    assert len(list(directory.glob('radio4g-scan-trace-*.log')))==3
                return case,{'status':'PASS','player_traces':len(files)}
            except Exception:return case,{'status':'FAIL','error':traceback.format_exc()}
        with concurrent.futures.ThreadPoolExecutor(max_workers=4) as pool:
            for case,result in pool.map(run,['normal','dab-counter','cleanup-fault','rds-scan']):
                report['steps'][label+'-'+case]=result;save()
    report['status']='PASS' if all(v['status']=='PASS' for v in report['steps'].values()) else 'FAIL'
    save();print(json.dumps({'status':report['status'],'report':str(out/'report.json')}))
    return report['status']!='PASS'
if __name__=='__main__':raise SystemExit(main())
