#!/usr/bin/env python3
"""Review two emitted offline candidates; no target access or activation."""
import argparse
import json
import os
from pathlib import Path
import subprocess
import sys
import manifest


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('first', type=Path)
    parser.add_argument('second', type=Path)
    parser.add_argument('output', type=Path)
    args = parser.parse_args()
    work = Path(os.environ['RADIONOVELLI_BUILD_ROOT']).resolve()
    output = args.output.resolve()
    if output.exists() or work not in output.parents:
        parser.error('new output under build root required')
    output.mkdir(parents=True)
    report = dict(schema='radio4g-delivery-review-v1', status='FAIL',
                  live_qualification='NOT_RUN', activation_authorized=False, steps={})
    def record(name, passed, evidence):
        report['steps'][name] = dict(status='PASS' if passed else 'FAIL', evidence=evidence)
    for index, bundle in enumerate((args.first.resolve(), args.second.resolve())):
        for name in ('SHA256SUMS', 'TRANSFER-SHA256SUMS'):
            result = subprocess.run(['sha256sum', '-c', name], cwd=bundle, capture_output=True, text=True)
            log = f'checksums-{index}-{name}.log'
            (output / log).write_text(result.stdout + result.stderr)
            record(f'checksums-{index}-{name}', result.returncode == 0, log)
        for kind in ('system', 'app'):
            doc = json.loads((bundle / (kind + '-manifest.json')).read_text())
            manifest.verify(doc, bundle / (kind + '-payload'), doc['runtime_id'], doc['hardware_profile'])
        record(f'component-manifests-{index}', True, 'system-manifest.json; app-manifest.json')
    left = manifest.sha(args.first / 'payload.tar.gz')
    right = manifest.sha(args.second / 'payload.tar.gz')
    record('reproducibility', left == right, dict(first=left, second=right))
    with (output / 'stage.log').open('w') as log:
        result = subprocess.run([sys.executable, Path(__file__).with_name('test_stage.py'), args.first],
                                stdout=log, stderr=subprocess.STDOUT, timeout=300)
    record('delivered-stage-faults', result.returncode == 0, 'stage.log')
    gate = json.loads((args.first / 'reports/r07.json').read_text())
    contracts = json.loads((args.first / 'reports/contracts.json').read_text())
    record('r07-r06', gate['status'] == 'PASS', 'reports/r07.json')
    record('contracts', contracts['status'] == 'PASS', 'reports/contracts.json')
    report['candidate'] = json.loads((args.first / 'release-manifest.json').read_text())
    report['payload_sha256'] = left
    passed = all(s['status'] == 'PASS' for s in report['steps'].values())
    report['status'] = 'PASS' if passed else 'FAIL'
    report['offline_delivery_verified'] = passed
    report['requirements'] = []
    for requirement in json.loads(Path(__file__).with_name('requirements.json').read_text())['requirements']:
        row = dict(requirement)
        row['offline_status'] = 'PASS' if passed else 'BLOCKED'
        row['live_status'] = 'NOT_RUN'
        row['closure_status'] = 'BLOCKED' if row['id'] in ('L01.poweroff', 'L04.microsd') else 'NON CONCLUSIVO'
        row['offline_scope'] = 'Software contracts only; not proof of hardware or historical media defect'
        row['evidence'] = ['reports/r07.json', 'reports/contracts.json', 'runtime-inventory.json',
                           'feature-prerequisites.json', 'rollback-contract.json', 'stage.log']
        report['requirements'].append(row)
    (output / 'report.json').write_text(json.dumps(report, indent=2, sort_keys=True) + '\n')
    print(report['status'])
    return 0 if passed else 1


if __name__ == '__main__':
    sys.exit(main())
