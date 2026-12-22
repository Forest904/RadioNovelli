"""Verify derived scroll7 scope, hashes and ARM identity without target writes."""
import hashlib
import importlib.util
import json
from pathlib import Path
import subprocess
import tarfile
import tempfile

SOURCE = Path(__file__).resolve().parents[2]
REPO = SOURCE.parent
ORIGINAL = REPO / 'firmware/ui-prototype/v1-browser-r8-scroll7'
BUNDLE = REPO / 'firmware/ui-prototype/v1-browser-r8-scroll7-2gib-reviewed'


def load(name, path):
    spec = importlib.util.spec_from_file_location(name, path)
    module = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(module)
    return module


for root in (ORIGINAL, BUNDLE):
    for line in (root / 'SHA256SUMS').read_text().splitlines():
        expected, name = line.split('  ', 1)
        assert hashlib.sha256((root / name).read_bytes()).hexdigest() == expected, name
cpio = load('scroll7_verify_cpio', SOURCE / 'packaging/package-persistent.py')
before = cpio.entries(ORIGINAL / 'system/initramfs.cpio.gz')
after = cpio.entries(BUNDLE / 'system/initramfs.cpio.gz')
changed = {name for name in before if before[name] != after[name]}
expected = {'usr/bin/radio4g-' + suffix for suffix in
            ('boot', 'camera', 'install', 'inventory-p4', 'media-mount',
             'microphone', 'ui', 'v1-check')}
assert set(before) == set(after) and changed == expected
assert after['init'] == before['init']
for name in changed:
    if after[name][1].startswith(b'#!/bin/sh'):
        assert b'716800' not in after[name][1]
        assert b'3997696' not in after[name][1]
        assert b'10883072' not in after[name][1]
        assert b'radio4g-u28a-v1' not in after[name][1]
profile = json.loads((BUNDLE / 'build-profile.json').read_text())
assert profile['profile']['p10_sectors'] == 4194304
assert profile['profile']['p4_start'] == 7475200
assert profile['profile']['p4_sectors'] == 7405568
target = json.loads((BUNDLE / 'target.json').read_text())
assert target['rollback_bundle'] == 'p4-497eb99b5e6c3249'
identity = 'radio4g-device-v1 150100384753443452137d1358903400 436b6660-170a-4ad0-b345-cf950b83b59f'
with tempfile.TemporaryDirectory() as temp:
    runtime = Path(temp) / 'runtime'
    for name in ('bin/busybox', 'lib/ld-musl-armhf.so.1'):
        path = runtime / name
        path.parent.mkdir(parents=True, exist_ok=True)
        path.write_bytes(after[name][1])
        path.chmod(0o755)
    for program in ('radio4g-ui', 'radio4g-camera', 'radio4g-microphone'):
        file = Path(temp) / program
        file.write_bytes(after['usr/bin/' + program][1])
        file.chmod(0o755)
        assert subprocess.check_output(['qemu-arm', str(file), '--device-identity'], text=True).strip() == identity
        assert hashlib.sha256(file.read_bytes()).hexdigest() == profile['arm_program_sha256'][program]
    for script in ('stage-p10.sh', 'switch-boot.sh', 'check-v1.sh'):
        subprocess.run(['qemu-arm', '-0', 'busybox', '-L', str(runtime),
                        str(runtime / 'bin/busybox'), 'sh', '-n', str(BUNDLE / script)], check=True)
    for script in ('radio4g-boot', 'radio4g-install', 'radio4g-media-mount',
                   'radio4g-inventory-p4', 'radio4g-v1-check'):
        path = Path(temp) / script
        path.write_bytes(after['usr/bin/' + script][1])
        subprocess.run(['qemu-arm', '-0', 'busybox', '-L', str(runtime),
                        str(runtime / 'bin/busybox'), 'sh', '-n', str(path)], check=True)
for script in ('stage-p10.sh', 'switch-boot.sh', 'check-v1.sh'):
    subprocess.run(['sh', '-n', str(BUNDLE / script)], check=True)
with tarfile.open(BUNDLE / 'payload.tar.gz') as archive:
    names = set(archive.getnames())
    expected_names = {line.split('  ', 1)[1] for line in
                      (BUNDLE / 'SHA256SUMS').read_text().splitlines()} | {'SHA256SUMS'}
    assert names == expected_names
    for name in names:
        assert archive.extractfile(name).read() == (BUNDLE / name).read_bytes(), name
transfer = (BUNDLE / 'TRANSFER-SHA256SUMS').read_text().split('  ', 1)[0]
assert hashlib.sha256((BUNDLE / 'payload.tar.gz').read_bytes()).hexdigest() == transfer
print('SCROLL7_2GIB_OFFLINE_VERIFY_PASS changed=8 arm_identity=3 target_shell=8 payload=pass')
