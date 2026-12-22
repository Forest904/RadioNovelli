#!/usr/bin/env python3
"""Verify unchanged product baseline, focused regressions and trace timing."""
import hashlib
import json
import os
from pathlib import Path
import statistics
import subprocess
import sys
import time

ROOT = Path(__file__).resolve().parents[3]
APP = ROOT/'app'


def main():
    base = Path(os.environ['RADIONOVELLI_BUILD_ROOT']).resolve()/'firmware/ui-prototype'
    out = Path(sys.argv[1]).resolve()
    worker = Path(sys.argv[2]).resolve()
    qemu = Path(sys.argv[3]).resolve()
    assert base in out.parents
    out.mkdir(parents=True, exist_ok=False)
    report = {'status':'INCOMPLETE', 'product_modified':False, 'steps':{}}
    def save():
        (out/'report.json').write_text(json.dumps(report, indent=2)+'\n')
    def run(label, command, env=None):
        start=time.monotonic()
        r=subprocess.run(list(map(str,command)), cwd=ROOT, env=env, capture_output=True,
                         text=True, timeout=90)
        (out/(label+'.log')).write_text(r.stdout+r.stderr)
        report['steps'][label]={'exit':r.returncode,'seconds':round(time.monotonic()-start,4),
                                'command':list(map(str,command))}
        save()
        assert r.returncode==0, label
        return report['steps'][label]['seconds']
    baseline=base/'r07-dab-audit-20261104-01'
    hashes=json.loads((baseline/'source-hashes.json').read_text())
    product={n:h for n,h in hashes.items() if n.startswith(('app/','tools/prototype-ui/')) and not n.endswith('.md')}
    assert product, 'Missing baseline sources'
    report['baseline_differences']=[n for n,h in product.items()
        if not (ROOT/n).is_file() or hashlib.sha256((ROOT/n).read_bytes()).hexdigest()!=h]
    save()
    assert not report['baseline_differences'], 'Run preservation audit on matching historical checkout'
    report['unchanged_product_files']=len(product)
    gate=json.loads((baseline/'report.json').read_text())
    assert gate['status']=='PASS' and all(s['exit']==0 for s in gate['steps'].values())
    report['prior_gate']={'path':str(baseline),'status':gate['status'], 'steps':len(gate['steps'])}
    assert json.loads((worker/'report.json').read_text())['status']=='PASS'
    save()
    for name in ('uart-arm','fm-scan-pty-arm','dab-scan-arm','dab-identity-arm'):
        run(name,['qemu-arm',qemu/name])
    run('host-scan',['ctest','--test-dir',baseline/'host','-R','scan','--output-on-failure'])
    run('host-t4b',['ctest','--test-dir',baseline/'host','-R','t4b','--output-on-failure'])
    run('boundaries',['python3',APP/'verification/boundaries/check-boundaries.py'])
    for label, compiler, flags, runner in (
        ('host','gcc',[],[]),
        ('sanitizer','gcc',['-fsanitize=address,undefined','-fno-omit-frame-pointer','-no-pie'],[]),
        ('arm','arm-linux-gnueabihf-gcc',['-static'],['qemu-arm'])):
        binary=out/('buffer-'+label)
        sources=[ROOT/'tools/ram-test-6.18/dab/test-startup-buffer.c',
                 APP/'src/platform/tuner/t4b_uart.c', APP/'src/services/protocols/t4b_transaction.c',APP/'src/services/protocols/t4b_frame.c']
        run('buffer-build-'+label,[compiler,'-std=c11','-O2','-Wall','-Wextra','-Werror',
            '-I'+str(APP),*flags,*sources,'-lutil','-o',binary])
        run('buffer-'+label,[*runner,binary])
    # Sequential, interleaved samples: report noise; not a target performance gate.
    report['timing']={}
    for arch, runner, repeats in (('host',[],3),('arm',['qemu-arm'],1)):
        samples={'plain':[],'linked_off':[],'linked_on':[]}
        for i in range(repeats):
            for mode in samples:
                binary=worker/(arch if mode=='plain' else 'trace-'+arch)
                env=os.environ.copy(); env.pop('RADIO_DAB_LINK_TRACE',None)
                trace=Path('/tmp')/(out.name+'-'+arch+'-'+mode+'-'+str(i)+'.trace')
                assert not trace.exists()
                if mode=='linked_on': env['RADIO_DAB_LINK_TRACE']=str(trace)
                seconds=run('timing-'+arch+'-'+mode+'-'+str(i),[*runner,binary,'clean'],env)
                samples[mode].append(seconds)
                if mode=='linked_on':
                    data=trace.read_text(); assert 'dropped=0' in data.splitlines()[0]
                    (out/trace.name).write_text(data)
                else: assert not trace.exists()
        report['timing'][arch]={'seconds':samples,
            'median_seconds':{m:statistics.median(s) for m,s in samples.items()},
            'limit':'PTY on WSL, includes exit/export; not target UART latency'}
        save()
    report['status']='PASS'; save()
    print(json.dumps({'status':'PASS','report':str(out/'report.json')}))


if __name__=='__main__':
    main()
