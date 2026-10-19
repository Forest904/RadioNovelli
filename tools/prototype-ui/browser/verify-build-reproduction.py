"""Compare two independent offline kernel/app builds, including every module."""
import argparse
import hashlib
import json
from pathlib import Path

parser = argparse.ArgumentParser(description=__doc__)
parser.add_argument('--kernel', type=Path, required=True)
parser.add_argument('--kernel-repro', type=Path, required=True)
parser.add_argument('--app', type=Path, required=True)
parser.add_argument('--app-repro', type=Path, required=True)
parser.add_argument('--output', type=Path, required=True)
args = parser.parse_args()
report = {}
for kind, first, second, names in (
        ('kernel', args.kernel, args.kernel_repro,
         ['.config', 'arch/arm/boot/zImage'] + sorted(str(p.relative_to(args.kernel)) for p in args.kernel.rglob('*.ko'))),
        ('app', args.app, args.app_repro,
         ['radio4g-ui', 'radio4g-browser-launch', 'radio4g-browser-loop',
          'radio4g-browser-launch-diag', 'radio4g-browser-probe',
          'radio4g-camera', 'radio4g-microphone', 'device-identity.json'])):
    if first.resolve() == second.resolve():
        raise ValueError('Independent build outputs required')
    if kind == 'kernel' and sorted(str(p.relative_to(second)) for p in second.rglob('*.ko')) != names[2:]:
        raise ValueError('Different module inventories')
    for name in names:
        left, right = (first / name).read_bytes(), (second / name).read_bytes()
        if left != right:
            raise ValueError('Non-identical independent build: ' + kind + '/' + name)
        report[kind + '/' + name] = hashlib.sha256(left).hexdigest()
args.output.write_text(json.dumps({'result': 'PASS', 'identical': report,
                                  'scope': 'kernel, modules and application; not a second full Chromium build'},
                                 indent=2, sort_keys=True) + '\n')
print(f'PASS: {len(report)} independent-build artifacts byte-identical')
