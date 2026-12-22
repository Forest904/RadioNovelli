#!/usr/bin/env python3
"""Read-only comparison of retained live bundles and captures, offline only."""
import hashlib
import difflib
import importlib.util
import json
import os
from pathlib import Path
import subprocess
import tarfile
import tempfile

ROOT=Path(__file__).resolve().parents[3]
APP=ROOT/'app'
WORK=Path(os.environ['RADIONOVELLI_BUILD_ROOT'])
spec=importlib.util.spec_from_file_location('cpio',APP/'packaging/package-persistent.py')
cpio=importlib.util.module_from_spec(spec); spec.loader.exec_module(cpio)
bundles={
    'scroll7':ROOT/'firmware/ui-prototype/v1-browser-r8-scroll7',
    'R07':WORK/'firmware/ui-prototype/r07-gate-20261023-03/payload-a',
    'corrective':ROOT/'firmware/ui-prototype/r07-live-corrective-20261029-01-delivery/bundle',
}
report={'bundles':{},'captures':{}}
for name,bundle in bundles.items():
    entries=cpio.entries(bundle/'system/initramfs.cpio.gz')
    service=entries['usr/bin/radio4g-app'][1]
    report['bundles'][name]={
        'initramfs_sha256':hashlib.sha256((bundle/'system/initramfs.cpio.gz').read_bytes()).hexdigest(),
        'service_sha256':hashlib.sha256(service).hexdigest(),
        'runtime_start':b'radio4g-browser-runtime start' in service,
        'idle_guard':b'radio4g-browser-launch --idle' in service,
        'browser_api':b'--browser-api' in service,
    }
    with tarfile.open(bundle/'sources.tar.gz') as archive:
        names=[n for n in archive.getnames() if n.endswith('/cd_audio.c')]
        assert len(names)==1,names
        cd=archive.extractfile(names[0]).read()
        report['bundles'][name]['cd_source_sha256']=hashlib.sha256(cd).hexdigest()
    if name=='corrective':
        with tempfile.TemporaryDirectory() as directory:
            script=Path(directory)/'service.sh'; script.write_bytes(service)
            result=subprocess.run(['python3',str(APP/'components/browser/test_service_start.py'),str(script)],capture_output=True,text=True)
            assert result.returncode!=0, 'regression test must detect the shipped defect'
            report['bundles'][name]['new_service_contract']='EXPECTED_FAIL'
assert all(report['bundles'][name]['runtime_start'] for name in ('scroll7','R07'))
assert not report['bundles']['corrective']['runtime_start']
assert not report['bundles']['corrective']['idle_guard']
assert not report['bundles']['corrective']['browser_api']
for name in ('r07-collective-live-20261103-01','r07-collective-live-20261103-01b',
             'r07-cd-buffer-live-20261030-01','r07-cd-buffer-live-20261030-01b'):
    directory=ROOT/'firmware/evidence/serial'/name
    count=0
    for line in (directory/'SHA256SUMS').read_text().splitlines():
        expected,file=line.split(maxsplit=1)
        assert hashlib.sha256((directory/file.lstrip('*')).read_bytes()).hexdigest()==expected,(name,file)
        count+=1
    report['captures'][name]={'verified_files':count}
old=subprocess.check_output(['git','show','1631b2b:tools/prototype-ui/platform/cd_audio.c'],cwd=ROOT).decode()
new=(APP/'src/platform/media/cd_audio.c').read_text()
old=old.replace('\r\n','\n')
assert old.split('static bool toc(')[0].replace('state==CD_ERROR)', 'state==CD_ERROR || state==CD_WAITING)')==new.split('static bool toc(')[0]
assert old.split('static bool cd_volume(')[1].split('static void *worker(')[0]==new.split('static bool cd_volume(')[1].split('static void *worker(')[0]
anchor='        if(opened) {\n            char address'
assert old.split(anchor)[1]==new.split(anchor)[1]
report['cd_30_october_pcm_route_playback_preserved']=True
report['cd_delta_from_30_october']=''.join(difflib.unified_diff(old.splitlines(True),new.splitlines(True),fromfile='30-October',tofile='candidate'))
print(json.dumps(report,indent=2))
