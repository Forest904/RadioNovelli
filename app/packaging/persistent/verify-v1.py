"""Verify hashes, reproduction, ARM identity/API and target BusyBox shell syntax offline."""
import argparse
import importlib.util
import json
import os
from pathlib import Path
import subprocess

source = Path(__file__).resolve().parents[2]
spec = importlib.util.spec_from_file_location('v1pack', source / 'packaging/package-v1.py')
pack = importlib.util.module_from_spec(spec)
spec.loader.exec_module(pack)
p = argparse.ArgumentParser(description=__doc__)
p.add_argument('bundle', type=Path)
p.add_argument('reproduction', type=Path)
p.add_argument('output', type=Path)
a = p.parse_args()
a.output.mkdir(parents=True, exist_ok=False)
for manifest in ('SHA256SUMS', 'TRANSFER-SHA256SUMS'):
    for line in (a.bundle / manifest).read_text().splitlines():
        expected, name = line.split('  ', 1)
        data = (a.bundle / name).read_bytes()
        assert pack.sha(data) == expected, name
        assert data == (a.reproduction / name).read_bytes(), name
cpio = pack.load('verify_cpio', source / 'packaging/package-persistent.py')
entries = cpio.entries(a.bundle / 'system/initramfs.cpio.gz')
identity = entries['etc/radio4g-device-identity'][1].decode().strip()
reports = {}
for name in ('radio4g-ui', 'radio4g-camera', 'radio4g-microphone'):
    binary = a.output / name
    binary.write_bytes(entries['usr/bin/' + name][1]); binary.chmod(0o755)
    result = subprocess.check_output(['qemu-arm', str(binary), '--device-identity'], text=True).strip()
    assert result == identity, name
    reports[name] = result
assert subprocess.check_output(['qemu-arm', str(a.output/'radio4g-ui'), '--camera-api'], text=True).strip() == 'radio4g-camera-v1'
assert subprocess.check_output(['qemu-arm', str(a.output/'radio4g-microphone'), '--api'], text=True).strip() == 'radio4g-microphone-v1'
assert (a.bundle/'app/radio4g-ui').read_bytes() == entries['usr/bin/radio4g-ui'][1]
for name in ('bin/busybox', 'lib/ld-musl-armhf.so.1'):
    path = a.output / 'runtime' / name
    path.parent.mkdir(parents=True, exist_ok=True)
    path.write_bytes(entries[name][1]); path.chmod(0o755)
scripts = {'stage-p10.sh': (a.bundle/'stage-p10.sh').read_bytes()}
for name, record in entries.items():
    if name.startswith(('usr/bin/radio4g-', 'usr/bin/cellular-')) and record[1].startswith(b'#!/bin/sh'):
        scripts[name.rsplit('/', 1)[1]] = record[1]
for name, data in scripts.items():
    path = a.output / name
    path.write_bytes(data)
    subprocess.run(['qemu-arm', '-0', 'busybox', '-L', str(a.output/'runtime'),
                    str(a.output/'runtime/bin/busybox'), 'sh', '-n', str(path)], check=True)
# Exercise the pinned PPP runtime under the bundled musl loader, offline.
for name in ('usr/sbin/pppd', 'usr/sbin/chat', 'usr/lib/libssl.so.3', 'usr/lib/libcrypto.so.3',
             'usr/lib/libpcap.so.1.10.7', 'usr/lib/ossl-modules/legacy.so', 'etc/ppp/options'):
    path = a.output / 'runtime' / name
    path.parent.mkdir(parents=True, exist_ok=True)
    path.write_bytes(entries[name][1]); path.chmod(0o755)
lib = a.output/'runtime/usr/lib'
(lib/'libpcap.so.1').symlink_to('libpcap.so.1.10.7')
(lib/'libc.musl-armv7.so.1').symlink_to('../../lib/ld-musl-armhf.so.1')
ppp = subprocess.check_output(['qemu-arm', '-L', str((a.output/'runtime').resolve()), str(a.output/'runtime/lib/ld-musl-armhf.so.1'),
    '--library-path', str(lib), str(a.output/'runtime/usr/sbin/pppd'), '--version'], stderr=subprocess.STDOUT, text=True,
    env=dict(os.environ, OPENSSL_MODULES=str((lib/'ossl-modules').resolve())))
assert '2.5.2' in ppp, ppp
for program in ('cellular-at', 'cellular-status', 'cellular-control', 'cellular-ppp', 'radio4g-boardctl'):
    name = 'boardctl' if program == 'radio4g-boardctl' else program
    binary = a.output/program; binary.write_bytes(entries['usr/bin/'+name][1]); binary.chmod(0o755)
    result = subprocess.run(['qemu-arm', str(binary)] if program != 'cellular-status' else ['qemu-arm', str(binary), '--invalid-offline-argument'], capture_output=True)
    assert result.returncode == 2, program
report = {'hashes': 'pass', 'payload_reproduction': 'byte-identical', 'ARM_identity': reports,
          'ARM_API': 'pass', 'PPP_runtime': ppp.strip(), 'LTE_helpers_usage': 'pass', 'target_shell_syntax_scripts': len(scripts), 'live_validated': False}
(a.output/'verification.json').write_text(json.dumps(report, indent=2)+'\n')
print(json.dumps(report, indent=2))
