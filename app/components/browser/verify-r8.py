"""Strict offline candidate verification. Never run staging or boot commands."""
import argparse
import hashlib
import importlib.util
import json
from pathlib import Path
import re
import subprocess
import tempfile
import uuid

SOURCE = Path(__file__).resolve().parents[2]


def load(name, path):
    spec = importlib.util.spec_from_file_location(name, path)
    module = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(module)
    return module


def hashes(root, manifest):
    checked = set()
    for line in (root / manifest).read_text().splitlines():
        digest, name = line.split('  ', 1)
        path = (root / name).resolve()
        if not path.is_relative_to(root.resolve()) or name in checked:
            raise ValueError('Invalid manifest path')
        if hashlib.sha256(path.read_bytes()).hexdigest() != digest:
            raise ValueError('Hash mismatch: ' + name)
        checked.add(name)
    return checked


parser = argparse.ArgumentParser(description=__doc__)
parser.add_argument('bundle', type=Path)
parser.add_argument('--baseline', type=Path, required=True)
parser.add_argument('--runtime', type=Path, help='Required external runtime for a split payload')
args = parser.parse_args()
root = args.bundle
files = hashes(root, 'SHA256SUMS')
hashes(root, 'TRANSFER-SHA256SUMS')
hashes(args.baseline, 'SHA256SUMS')
hashes(args.baseline, 'TRANSFER-SHA256SUMS')
cpio = load('verify_r8_cpio', SOURCE / 'packaging/package-persistent.py')
before = cpio.entries(args.baseline / 'system/initramfs.cpio.gz')
after = cpio.entries(root / 'system/initramfs.cpio.gz')
target = json.loads((root / 'target.json').read_text())
report = json.loads((root / 'preservation.json').read_text())
runtime = json.loads((root / 'browser/runtime-report.json').read_text())
if target != json.loads((args.baseline / 'target.json').read_text()):
    raise ValueError('Target/installed rollback changed')
if report['baseline_candidate'] != 'p4-f18f3d3cd80c5b95' or report['live_validated']:
    raise ValueError('Invalid qualification claim')
difference = sorted(k for k in before.keys() | after.keys() if before.get(k) != after.get(k))
if difference != report['changed_entries']:
    raise ValueError('Preservation report differs from actual initramfs')
allowed = {'usr/bin/radio4g-ui', 'usr/bin/radio4g-boot', 'usr/bin/radio4g-app',
           'usr/bin/radio4g-browser-launch', 'usr/bin/radio4g-browser-loop',
           'usr/bin/radio4g-browser-runtime',
           'etc/radio4g-browser.sha256'} | {name for name in before if name.endswith('.ko')}
if 'bridge_controls_sha256' in report:
    allowed.update({'usr/share/radio4g-browser', 'usr/bin/radio4g-browser-launch-diag',
                    'usr/bin/radio4g-browser-probe',
                    *('usr/share/radio4g-browser/' + n for n in ('bridge.py', 'cdp.py', 'url.py', 'asound.conf'))})
    import tarfile
    with tarfile.open(root / 'sources.tar.gz') as source_archive:
        prefix = ('app/components/browser/' if 'app/components/browser/bridge.py' in
                  source_archive.getnames() else 'tools/prototype-ui/browser/')
        for name in ('bridge.py', 'cdp.py', 'url.py', 'asound.conf'):
            data = after['usr/share/radio4g-browser/' + name][1]
            if (hashlib.sha256(data).hexdigest() != report['bridge_controls_sha256'][name] or
                    data != source_archive.extractfile(prefix + name).read()):
                raise ValueError('Initramfs controls differ from recorded sources: ' + name)
    if b'/usr/share/radio4g-browser' not in after['usr/bin/radio4g-browser-launch'][1]:
        raise ValueError('Launcher does not select initramfs controls')
if set(difference) - allowed:
    raise ValueError('Unexpected changes beyond browser/kernel integration')
if report['installed_rollback'] != target['previous_boot'] or report['identity'] != {
        key: target[key] for key in ('cid', 'p4_uuid')}:
    raise ValueError('Preservation identity/rollback mismatch')
for name in ('radio4g-ui', 'radio4g-camera', 'radio4g-microphone'):
    binary = after['usr/bin/' + name][1]
    if target['cid'].encode() not in binary or uuid.UUID(target['p4_uuid']).bytes not in binary:
        raise ValueError('Binary identity mismatch: ' + name)
    if uuid.UUID('2050957e-f703-4505-9f4c-41047bf8f2c6').bytes in binary:
        raise ValueError('Stale media identity: ' + name)
for name, value in before.items():
    if name.startswith('usr/share/radio4g-wifi') or name.startswith('lib/firmware/') or name in (
        'usr/bin/wpa_supplicant', 'usr/bin/wpa_cli', 'usr/bin/radio4g-wifi-certificates',
        'usr/bin/radio4g-camera', 'usr/bin/radio4g-microphone', 'init'):
        if after.get(name) != value:
            raise ValueError('Legacy entry changed: ' + name)
if (root / 'system/board.dtb').read_bytes() != (args.baseline / 'system/board.dtb').read_bytes():
    raise ValueError('DTB differs')
if (root / 'app/radio4g-ui').read_bytes() != after['usr/bin/radio4g-ui'][1]:
    raise ValueError('External app/initramfs UI differ')
if not (root / 'app/radio4g-ui').stat().st_mode & 0o111:
    raise ValueError('External UI is not executable')
loop = after['usr/bin/radio4g-browser-loop'][1]
if (loop[:5] != b'\x7fELF\x01' or loop[18:20] != b'\x28\0' or
        not int.from_bytes(loop[36:40], 'little') & 0x400):
    raise ValueError('ARM hard-float loop helper missing from initramfs')
if b'radio4g-browser-loop "$image"' not in after['usr/bin/radio4g-browser-runtime'][1]:
    raise ValueError('Browser runtime does not use the reviewed loop helper')
app_service = after['usr/bin/radio4g-app'][1].decode()
if app_service.count('--browser-api') != 2 or 'radio4g-browser-launch --idle || return 1' not in app_service:
    raise ValueError('Browser app-update compatibility or cleanup guard missing')
if subprocess.check_output(['qemu-arm', '-cpu', 'cortex-a9', str(root / 'app/radio4g-ui'),
                            '--browser-api'], text=True, timeout=20).strip() != 'radio4g-browser-v2':
    raise ValueError('UI browser contract mismatch')
image = args.runtime if report.get('runtime_external') else root / 'browser/runtime.squashfs'
if image is None:
    raise ValueError('External runtime must be supplied for verification')
image_hash = hashlib.sha256(image.read_bytes()).hexdigest()
if report.get('runtime_external'):
    reference = json.loads((root / 'browser/runtime-reference.json').read_text())
    if (reference['sha256'] != image_hash or reference['bytes'] != image.stat().st_size or
            reference['included_in_payload'] or 'browser/runtime.squashfs' in files):
        raise ValueError('External runtime reference mismatch')
if runtime['runtime_sha256'] != image_hash or after['etc/radio4g-browser.sha256'][1].decode().strip() != image_hash:
    raise ValueError('Runtime/image manifest mismatch')
embedded = json.loads(subprocess.check_output(['unsquashfs', '-cat', str(image),
    'usr/share/radio4g-browser/runtime.json']))
if embedded != {key: value for key, value in runtime.items() if key != 'runtime_sha256'}:
    raise ValueError('Embedded runtime manifest differs from external report')
policy_in_image = json.loads(subprocess.check_output(['unsquashfs', '-cat', str(image),
    'etc/chromium/policies/managed/radio4g.json']))
if policy_in_image != runtime['managed_policy']:
    raise ValueError('Managed Chromium policy differs inside image')
if (not runtime['dependencies_verified'] or runtime['live_validated'] or
        not runtime['chrome_root_store_only'] or runtime['browser_variant'] != 'Chromium headless_shell'):
    raise ValueError('Runtime qualification or trust configuration mismatch')
if report['chromium_version'] != runtime['chromium'] or report['browser_variant'] != runtime['browser_variant']:
    raise ValueError('Browser version or variant differs between reports')
if runtime['managed_policy'] != json.loads((SOURCE / 'components/browser/policies.json').read_text()):
    raise ValueError('Runtime policy differs from reviewed source')
if runtime['debian_packages'] != json.loads((SOURCE / 'components/browser/runtime-packages.json').read_text()):
    raise ValueError('Runtime package lock differs')
if runtime['public_ca_assets'] != json.loads((SOURCE / 'components/browser/trust-assets.json').read_text()):
    raise ValueError('Public trust asset lock differs')
stage = (root / 'stage-p10.sh').read_text()
if re.search(r'@[A-Z_]+@', stage) or 'saveenv' in stage or 'mkfs' in stage:
    raise ValueError('Unsafe/unresolved staging template')
if '/persist/bundles/' + report['bundle_id'] not in stage or 'runtime.squashfs' not in stage:
    raise ValueError('Staging identity/image missing')
with tempfile.TemporaryDirectory() as temporary:
    for name in ('usr/bin/radio4g-app', 'usr/bin/radio4g-boot', 'usr/bin/radio4g-browser-runtime'):
        path = Path(temporary) / Path(name).name
        path.write_bytes(after[name][1])
        subprocess.run(['sh', '-n', str(path)], check=True)
    subprocess.run(['sh', '-n', str(root / 'stage-p10.sh')], check=True)
    subprocess.run(['python3', str(SOURCE / 'components/browser/audit-baseline.py'), '--baseline', str(args.baseline),
                    '--kernel-config', str(root / 'system/kernel.config'), '--output', str(Path(temporary) / 'audit.json')], check=True)
    # Verify archive paths and payload against independently hashed unpacked files.
    import tarfile
    with tarfile.open(root / 'payload.tar.gz') as archive:
        expected = files | {'SHA256SUMS'}
        members = archive.getmembers()
        if {m.name for m in members} != expected or len(members) != len(expected):
            raise ValueError('Payload member list mismatch')
        for member in members:
            if member.name == 'app/radio4g-ui' and not member.mode & 0o111:
                raise ValueError('Payload UI is not executable')
            if not member.isfile() or archive.extractfile(member).read() != (root / member.name).read_bytes():
                raise ValueError('Payload content mismatch: ' + member.name)
print(json.dumps({'result': 'PASS', 'bundle_id': report['bundle_id'], 'hashed_files': len(files),
                  'reviewed_initramfs_changes': len(difference), 'live_validated': False}, indent=2))
