"""Add the U05 display/touch application to the qualified ram13q baseline."""
import argparse
import gzip
import hashlib
import json
from pathlib import Path
import shutil
import subprocess
import sys

parser = argparse.ArgumentParser()
parser.add_argument('--build', type=Path, required=True)
parser.add_argument('--output', type=Path, required=True)
args = parser.parse_args()
source = Path(__file__).resolve().parents[1]
repo = source.parent
baseline = repo / 'firmware/ram-test-6.18/artifacts-ram13q-bluetooth-bondable'
expected = {
    'zImage': '766b72f1b7d2858c7fcbe483205ef3ad40524f7e1ee05b6ba39dd4c939d4ea0d',
    'board.dtb': '2cd613c87928c3ac28d5fb6b61e6a038c843b12220f8f20d438f52666037a47b',
    'kernel.config': 'e1ea4320cef1de874eb40ea98672258ce0bd935e6d2ff74fe6e713115704657c',
    'initramfs.cpio.gz': '8d12ce7a6973f27f8685af52a72ec940456d43133d882f39a7e027b4d344cdf7',
}
for name, digest in expected.items():
    if hashlib.sha256((baseline / name).read_bytes()).hexdigest() != digest:
        raise SystemExit(f'Baseline hash mismatch: {name}')

payload = args.build / 'payload-u05'
files = {
    'usr/bin/radio4g-ui': args.build / 'radio4g-ui',
    'usr/bin/radio4g-ui-run': source / 'scripts/development/run-ram.sh',
    'usr/share/radio4g-ui/DejaVu-LICENSE.txt': repo / 'firmware/ui-prototype/deps/DejaVu-LICENSE.txt',
    'usr/share/radio4g-ui/LVGL-LICENSE.txt': args.build / '_deps/lvgl-src/LICENCE.txt',
}
for name, origin in files.items():
    destination = payload / name
    destination.parent.mkdir(parents=True, exist_ok=True)
    shutil.copyfile(origin, destination)
# Catch stale additions instead of silently carrying them into the image.
actual = {p.relative_to(payload).as_posix() for p in payload.rglob('*') if p.is_file()}
if actual != set(files):
    raise SystemExit(f'Unexpected payload files: {actual ^ set(files)}')
subprocess.run([sys.executable, str(repo / 'tools/ram-test-6.18/common/repack-initramfs.py'),
                '--base', str(baseline / 'initramfs.cpio.gz'),
                '--payload-dir', str(payload), '--output', str(args.output)], check=True)

def entries(path):
    data = gzip.decompress(path.read_bytes())
    result = {}
    offset = 0
    while True:
        if data[offset:offset + 6] != b'070701':
            raise ValueError('Expected newc archive')
        header = [int(data[offset + 6 + i * 8:offset + 14 + i * 8], 16) for i in range(13)]
        name = data[offset + 110:offset + 109 + header[11]].decode().removeprefix('./')
        offset = (offset + 110 + header[11] + 3) & ~3
        content = data[offset:offset + header[6]]
        offset = (offset + header[6] + 3) & ~3
        if name == 'TRAILER!!!':
            return result
        result[name] = (header[1], content, header[9], header[10])

before = entries(baseline / 'initramfs.cpio.gz')
after = entries(args.output / 'initramfs.cpio.gz')
changed = [name for name, value in before.items() if after.get(name) != value]
if changed:
    raise SystemExit(f'Baseline entries changed: {changed}')
for name in ('zImage', 'board.dtb', 'kernel.config'):
    if (args.output / name).read_bytes() != (baseline / name).read_bytes():
        raise SystemExit(f'Baseline artifact changed: {name}')
report = {
    'baseline': baseline.name,
    'preserved_entries': len(before),
    'added_entries': sorted(set(after) - set(before)),
    'payload_sha256': {name: hashlib.sha256(path.read_bytes()).hexdigest() for name, path in files.items()},
    'live_validated': False,
}
(args.output / 'u05-preservation.json').write_text(json.dumps(report, indent=2) + '\n')
print(f'PASS: {len(before)} baseline entries unchanged; kernel, DTB and config identical')
