#!/usr/bin/env python3
"""Offline corrective delivery gate. No target connection or installation."""
import argparse
import hashlib
import json
import os
from pathlib import Path
import subprocess
import sys

HERE=Path(__file__).resolve().parent
ROOT=HERE.parents[2]
parser=argparse.ArgumentParser(description=__doc__)
parser.add_argument('--gate',type=Path,required=True)
parser.add_argument('--camera',type=Path,required=True)
parser.add_argument('--output',type=Path,required=True)
parser.add_argument('--loop-report',type=Path,required=True)
args=parser.parse_args()
assert not args.output.exists()
args.output.mkdir(parents=True)
report={'schema':'radio4g-r07-corrective-offline-v1','status':'OPEN','steps':{},'live':'NON ESEGUITO'}
loop=json.loads(args.loop_report.read_text())
assert loop['exit']==0 and 'BROWSER_RUNTIME_RELEASE confirmed=1' in loop['stdout']
assert 'BROWSER_RUNTIME_START_TEST verified=1 bad_hash_refused=1 idempotent=1' in loop['stdout']
assert loop['runtime_sha256']==hashlib.sha256((ROOT/'tools/prototype-ui/browser/runtime.sh').read_bytes()).hexdigest()
(args.output/'runtime-loop.json').write_bytes(args.loop_report.read_bytes())
report['steps']['runtime-loop']={'exit':0,'evidence':'runtime-loop.json'}


def run(name,command):
    with (args.output/(name+'.log')).open('w') as log:
        result=subprocess.run(command,cwd=ROOT,stdout=log,stderr=subprocess.STDOUT)
    report['steps'][name]={'exit':result.returncode,'command':list(map(str,command))}
    (args.output/'report.json').write_text(json.dumps(report,indent=2)+'\n')
    assert result.returncode==0,name


def digest(path):
    return hashlib.sha256(path.read_bytes()).hexdigest()


run('camera-pm',['python3',HERE.parent/'camera/test-runtime-pm.py',
                Path(os.environ['RADIONOVELLI_BUILD_ROOT'])/'linux-microphone-r4'])
run('mmc',['python3',HERE/'test_optical.py'])
run('baseline-audit',['python3',HERE/'audit-baselines.py'])
run('pending-evidence-audit',['python3',HERE/'audit-pending.py'])
run('cd-eject-after-error',['python3',HERE/'test_cd_error.py',args.gate/'host'])
run('cd-notready-before',['python3',HERE/'test_cd_notready.py',args.gate/'host'])
run('cd-wait-ui',['python3',HERE/'test_cd_wait_ui.py',args.gate/'host',args.output/'cd-ui'])
run('runtime-stop',['python3',ROOT/'tools/prototype-ui/browser/test_runtime_stop.py'])
run('manager',['python3',ROOT/'tools/prototype-ui/tests/persistent_test.py'])
run('browser-manager',['python3',HERE/'test_browser_manager.py'])
for variant in ('a','b'):
    bundle=args.output/('bundle-'+variant)
    run('package-'+variant,['python3',HERE/'package.py','--gate',args.gate,
        '--camera',args.camera,'--output',bundle])
    run('stage-'+variant,['python3',HERE/'test_stage.py',bundle])
    with (args.output/('checksums-'+variant+'.log')).open('w') as log:
        subprocess.run(['sha256sum','-c','SHA256SUMS'],cwd=bundle,stdout=log,stderr=subprocess.STDOUT,check=True)
    for api,expected in (('--camera-api','radio4g-camera-v1'),('--browser-api','radio4g-browser-v2')):
        binary=bundle/'app/radio4g-ui'; binary.chmod(0o755)
        result=subprocess.check_output(['qemu-arm',str(binary),api],text=True).strip()
        assert result==expected,(api,result)
    identity=subprocess.check_output(['qemu-arm',str(binary),'--device-identity'],text=True).strip()
    assert identity=='radio4g-device-v1 150100384753443452137d1358903400 436b6660-170a-4ad0-b345-cf950b83b59f'
left=args.output/'bundle-a'; right=args.output/'bundle-b'
assert digest(left/'payload.tar.gz')==digest(right/'payload.tar.gz')
inventory=json.loads((left/'source-hashes.json').read_text())
for name,expected in inventory.items():
    assert digest(ROOT/name)==expected, 'source changed: '+name
report.update(status='PASS',bundle=json.loads((left/'preservation.json').read_text())['bundle_id'],
    payload_sha256=digest(left/'payload.tar.gz'),app_sha256=digest(left/'app/radio4g-ui'),
    initramfs_sha256=digest(left/'system/initramfs.cpio.gz'),
    source_stable=True,payload_reproducible=True,
    limits=['No RF reference/live target test; DAB zero-service cause remains unassigned',
            'Bluetooth pending reconnect and microphone writer at shutdown ACK require live proof',
            'Acquired Camera/CD/Browser scope retained; no nationwide DAB qualification',
            'No eMMC durability qualification',
            'Temporary boot selection only; no persistent activation'])
(args.output/'report.json').write_text(json.dumps(report,indent=2)+'\n')
print(json.dumps(report,indent=2))
