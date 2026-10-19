"""Prepare review artifacts and import a verified r8 bundle into a NEW host store.

Does not rewrite/repackage the candidate, nor pretend its old geometry is
compatible with the proposal. No serial, mounts or device access.
"""
import argparse
import hashlib
import json
from pathlib import Path
import re
from manager import Store, encode, digest
from layout import propose, budget, CID, P4_UUID, P10_UUID


def verify_bundle(bundle):
    checked = {}
    for name in ('SHA256SUMS', 'TRANSFER-SHA256SUMS'):
        for line in (bundle/name).read_text().splitlines():
            h, relative = line.split('  ',1)
            path = bundle/relative
            if path.is_symlink() or not path.resolve().is_relative_to(bundle.resolve()):
                raise ValueError('Manifest path outside bundle or symlink')
            if digest(path) != h: raise ValueError('Bundle hash mismatch: ' + relative)
            checked[relative] = h
    return checked


def main():
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument('--bundle', required=True, type=Path)
    p.add_argument('--runtime', required=True, type=Path)
    p.add_argument('--output', required=True, type=Path)
    a = p.parse_args()
    if a.output.exists(): raise ValueError('New output directory required')
    checked = verify_bundle(a.bundle)
    ref = json.loads((a.bundle/'browser/runtime-reference.json').read_text())
    if a.runtime.is_symlink() or digest(a.runtime) != ref['sha256'] or a.runtime.stat().st_size != ref['bytes']:
        raise ValueError('Runtime reference mismatch')
    target = json.loads((a.bundle/'target.json').read_text())
    if target['cid'] != CID or target['p4_uuid'] != P4_UUID:
        raise ValueError('Wrong device')
    preservation = json.loads((a.bundle/'preservation.json').read_text())
    a.output.mkdir(parents=True)
    identity = {'cid': CID, 'p4_uuid': P4_UUID, 'p10_uuid': P10_UUID}
    (a.output/'identity.json').write_bytes(encode(identity))
    for mib in (1024,2048):
        (a.output/f'layout-{mib}.json').write_bytes(encode(propose(mib)))
    (a.output/'capacity.json').write_bytes(encode(budget()))
    sources = {**{'boot/'+name: str((a.bundle/'system'/name).resolve())
                  for name in ('zImage','board.dtb','initramfs.cpio.gz')},
               'app/radio4g-ui': str((a.bundle/'app/radio4g-ui').resolve()),
               'browser/runtime.squashfs': str(a.runtime.resolve())}
    manifest = {'schema': 1, 'id': preservation['bundle_id'],
                'identity': identity, 'layout': 'legacy-350m',
                'browser_api': 'radio4g-browser-v2',
                'components': {name: {'sha256': digest(Path(path)), 'bytes': Path(path).stat().st_size}
                               for name, path in sources.items()}}
    (a.output/'manifest.json').write_bytes(encode(manifest))
    (a.output/'sources.json').write_bytes(encode(sources))
    store = Store(a.output/'store')
    store.initialize(identity, 'legacy-350m')
    store.stage(manifest, sources)
    with store.locked() as state:
        store.verify_release(manifest['id'], state)
        (a.output/'store-verification.json').write_bytes(encode(state))
    # Locate geometry contracts without changing any baseline or historical builder.
    repo = Path(__file__).resolve().parents[4]
    hits = []
    for path in sorted((repo/'tools/prototype-ui').rglob('*')):
        if path.suffix not in ('.c','.sh','.py','.h','.cmake') or 'releases' in path.parts:
            continue
        for number,line in enumerate(path.read_text().splitlines(),1):
            if re.search(r'\b(?:3272704|716800|3997696|10883072)\b',line):
                hits.append({'file': str(path.relative_to(repo)), 'line': number, 'text': line.strip()})
    (a.output/'geometry-contracts.json').write_bytes(encode(hits))
    (a.output/'verification.json').write_bytes(encode({'bundle_hashes': checked,
        'runtime_sha256': ref['sha256'], 'store_import': 'PASS',
        'geometry_contracts': len(hits), 'target_adapter_installed': False,
        'radio_contacted': False, 'resize_executed': False,
        'old_bundle_compatible_with_new_layout': False}))
    # The input bundle/payload remain unchanged; independently confirm after import.
    if verify_bundle(a.bundle) != checked: raise ValueError('Input bundle changed')
    print('PASS offline import, source hashes, two layout proposals and geometry inventory')


if __name__ == '__main__': main()
