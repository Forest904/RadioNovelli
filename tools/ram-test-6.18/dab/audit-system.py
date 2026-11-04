#!/usr/bin/env python3
"""Compare retained system artifacts, not inferred runtime equivalence."""
import difflib
import hashlib
import importlib.util
import json
import os
import subprocess
from pathlib import Path
import sys

ROOT = Path(__file__).resolve().parents[3]


def sha(data):
    return hashlib.sha256(data).hexdigest()


def main():
    out = Path(sys.argv[1]).resolve()
    assert Path(os.environ['RADIONOVELLI_BUILD_ROOT']).resolve() in out.parents
    out.mkdir(parents=True, exist_ok=False)
    spec = importlib.util.spec_from_file_location('package', ROOT/'tools/prototype-ui/package-persistent.py')
    package = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(package)
    roots = {'r9': ROOT/'firmware/ram-test-6.18/artifacts-dab-r9-final/system',
             'candidate': ROOT/'firmware/ui-prototype/r07-pending-20261104-01-delivery/bundle/system'}
    report = {'runtime_equivalence_proven': False, 'systems': {}}
    inventories = {}
    trees = {}
    for label, directory in roots.items():
        entries = package.entries(directory/'initramfs.cpio.gz')
        inventories[label] = entries
        trees[label] = subprocess.check_output(['dtc','-I','dtb','-O','dts',
            str(directory/'board.dtb')], text=True, stderr=subprocess.DEVNULL)
        (out/(label+'.dts')).write_text(trees[label])
        report['systems'][label] = {
            'hashes': {n: sha((directory/n).read_bytes()) for n in
                       ('zImage', 'board.dtb', 'kernel.config', 'initramfs.cpio.gz')},
            'entries': {n: {'mode': mode, 'sha256': sha(data), 'size': len(data)}
                        for n, (mode, data, *_) in entries.items()}}
        for name, (mode, data, *_) in entries.items():
            if name=='init' or (name.startswith(('etc/', 'usr/bin/')) and
                (data.startswith(b'#!') or name.endswith('.conf'))):
                dest = out/label/name
                dest.parent.mkdir(parents=True, exist_ok=True)
                dest.write_bytes(data)
    old, new = inventories['r9'], inventories['candidate']
    report['added'] = sorted(set(new)-set(old))
    report['removed'] = sorted(set(old)-set(new))
    report['changed'] = sorted(n for n in old.keys() & new.keys() if old[n]!=new[n])
    report['identical'] = sorted(n for n in old.keys() & new.keys() if old[n]==new[n])
    for name in ('init',):
        (out/(name+'.diff')).write_text(''.join(difflib.unified_diff(
            old[name][1].decode().splitlines(True), new[name][1].decode().splitlines(True),
            fromfile='r9/'+name, tofile='candidate/'+name)))
    (out/'kernel-config.diff').write_text(''.join(difflib.unified_diff(
        (roots['r9']/'kernel.config').read_text().splitlines(True),
        (roots['candidate']/'kernel.config').read_text().splitlines(True),
        fromfile='r9/kernel.config', tofile='candidate/kernel.config')))
    (out/'board.diff').write_text(''.join(difflib.unified_diff(
        trees['r9'].splitlines(True), trees['candidate'].splitlines(True),
        fromfile='r9/board.dts', tofile='candidate/board.dts')))
    report['source_sha256']=sha(Path(__file__).read_bytes())
    (out/'report.json').write_text(json.dumps(report, indent=2)+'\n')
    print(json.dumps({key:len(report[key]) for key in ('added','removed','changed','identical')}))


if __name__=='__main__':
    main()
