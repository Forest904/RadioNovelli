#!/usr/bin/env python3
"""Copy a PASS offline delivery and reports into a new immutable local directory."""
import argparse
import hashlib
import json
from pathlib import Path
import shutil

p=argparse.ArgumentParser(description=__doc__)
p.add_argument('--system',type=Path,required=True)
p.add_argument('--gate',type=Path,required=True)
p.add_argument('--output',type=Path,required=True)
a=p.parse_args()
sha=lambda path:hashlib.sha256(path.read_bytes()).hexdigest()
system=json.loads((a.system/'report.json').read_text())
gate=json.loads((a.gate/'report.json').read_text())
assert system['status']=='PASS' and system['source_stable'] and system['payload_reproducible']
assert gate['status']=='PASS' and not gate['failures']
bundle=a.system/'bundle-a'
assert sha(bundle/'payload.tar.gz')==system['payload_sha256']==sha(a.system/'bundle-b/payload.tar.gz')
assert sha(bundle/'app/radio4g-ui')==system['app_sha256']
assert not a.output.exists(),'new delivery directory required'
a.output.mkdir(parents=True)
shutil.copytree(bundle,a.output/'bundle')
for path in a.system.iterdir():
    if path.is_file() and path.suffix in ('.log','.json'):
        shutil.copyfile(path,a.output/path.name)
if (a.system/'cd-ui').is_dir(): shutil.copytree(a.system/'cd-ui',a.output/'cd-ui')
(a.output/'gate').mkdir()
for path in a.gate.iterdir():
    if path.is_file() and path.suffix in ('.log','.json','.txt'):
        shutil.copyfile(path,a.output/'gate'/path.name)
shutil.copyfile(a.gate/'r06/report.json',a.output/'gate/r06-report.json')
inventory={path.relative_to(a.output).as_posix():sha(path)
           for path in sorted(a.output.rglob('*')) if path.is_file()}
(a.output/'DELIVERY-SHA256SUMS').write_text(''.join(f'{digest}  {name}\n' for name,digest in inventory.items()))
for name,digest in inventory.items(): assert sha(a.output/name)==digest,name
print(json.dumps({'delivery':str(a.output),'bundle':system['bundle'],
    'verified_files':len(inventory),'payload_sha256':system['payload_sha256'],
    'bytes':(a.output/'bundle/payload.tar.gz').stat().st_size,'live':'NON ESEGUITO'},indent=2))
