"""Offline ARM runtime assembly from verified downloaded Debian archives.

Refuses existing output. Does not install packages, execute maintainer scripts,
mount filesystems or touch the radio. Keep package copyrights in the image.
"""
import argparse
import hashlib
import json
import os
from pathlib import Path
import re
import shutil
import subprocess

parser = argparse.ArgumentParser(description=__doc__)
parser.add_argument('--packages', type=Path, required=True)
parser.add_argument('--output', type=Path, required=True)
parser.add_argument('--wayland-packages', type=Path,
                    help='Reviewed JSON lock for extra ARM Weston/Wayland archives in the package cache')
args = parser.parse_args()
if args.output.exists():
    raise SystemExit('Refusing to overwrite runtime output')
manifest = args.packages / 'SHA256SUMS.debs'
packages = []
for line in manifest.read_text().splitlines():
    digest, relative = line.split('  ', 1)
    package = (args.packages / 'debs' / relative).resolve()
    if not package.is_relative_to((args.packages / 'debs').resolve()):
        raise ValueError('Package outside archive directory')
    if hashlib.sha256(package.read_bytes()).hexdigest() != digest:
        raise ValueError('Package checksum differs')
    metadata = subprocess.check_output(['dpkg-deb', '-f', str(package), 'Package', 'Version', 'Architecture'], text=True)
    fields = dict(line.split(': ', 1) for line in metadata.splitlines())
    if fields['Architecture'] not in ('armhf', 'all'):
        raise ValueError('Unexpected runtime architecture')
    packages.append({'archive': package.name, 'sha256': digest, **fields})
locked = json.loads(Path(__file__).with_name('runtime-packages.json').read_text())
if args.wayland_packages:
    extra = json.loads(args.wayland_packages.read_text())
    base_names = {package['Package'] for package in locked}
    if any(package['Package'] in base_names for package in extra):
        raise ValueError('Wayland packages must extend the pinned browser base')
    locked.extend(extra)
if sorted(packages, key=lambda p: p['archive']) != sorted(locked, key=lambda p: p['archive']):
    raise ValueError('Runtime packages differ from reviewed version/hash lock')
args.output.mkdir(parents=True)
root = args.output.resolve()
for directory in ('usr/lib', 'usr/bin', 'usr/sbin'):
    (root / directory).mkdir(parents=True, exist_ok=True)
for name in ('lib', 'bin', 'sbin'):
    (root / name).symlink_to('usr/' + name)
for package in packages:
    subprocess.run(['dpkg-deb', '-x', str(args.packages / 'debs' / package['archive']), str(root)], check=True)
for directory in ('proc', 'run', 'dev/shm', 'opt/chromium', 'opt/bridge', 'etc', 'usr/share/radio4g-browser'):
    (root / directory).mkdir(parents=True, exist_ok=True)
if args.wayland_packages:
    (root / 'sys').mkdir(exist_ok=True)
for name in ('null', 'zero', 'random', 'urandom'):
    (root / 'dev' / name).touch()
(root / 'tmp').symlink_to('/run/tmp')
(root / 'etc/resolv.conf').write_text('')
(root / 'etc/passwd').write_text('root:x:0:0:root:/:/usr/sbin/nologin\nbrowser:x:490:490:Browser:/run/browser:/usr/sbin/nologin\n')
(root / 'etc/group').write_text('root:x:0:\nbrowser:x:490:\n')
(root / 'etc/nsswitch.conf').write_text('passwd: files\ngroup: files\nhosts: files dns\n')
(root / 'etc/hosts').write_text('127.0.0.1 localhost\n::1 localhost\n')
# Do not run maintainer scripts or activate the older Debian CA collection.
# Chromium retains its separate built-in Chrome Root Store and constraints.
trust_file = Path(__file__).with_name('trust-assets.json')
trust_assets = json.loads(trust_file.read_text())
for name, asset in trust_assets.items():
    if hashlib.sha256((args.packages / name).read_bytes()).hexdigest() != asset['sha256']:
        raise ValueError('Public trust asset differs from reviewed lock: ' + name)
public_ca = (args.packages / 'cacert-2026-09-25.pem').read_bytes()
certificates = re.findall(rb'-----BEGIN CERTIFICATE-----.*?-----END CERTIFICATE-----\n', public_ca, re.S)
if len(certificates) != trust_assets['cacert-2026-09-25.pem']['certificate_count']:
    raise ValueError('Public CA bundle certificate count differs')
certdir = root / 'etc/ssl/certs'
certdir.mkdir(parents=True, exist_ok=True)
if list(certdir.iterdir()):
    raise ValueError('Unexpected pre-existing active CA store')
(certdir / 'ca-certificates.crt').write_bytes(public_ca)
collisions = {}
for index, certificate in enumerate(certificates):
    path = certdir / f'mozilla-{index:03}.pem'
    path.write_bytes(certificate)
    cert_hash = subprocess.check_output(['openssl', 'x509', '-in', str(path),
                                        '-noout', '-subject_hash'], text=True).strip()
    index = collisions.get(cert_hash, 0)
    collisions[cert_hash] = index + 1
    (certdir / f'{cert_hash}.{index}').symlink_to(path.name)
licenses = root / 'usr/share/radio4g-browser/licenses'
licenses.mkdir(parents=True, exist_ok=True)
shutil.copyfile(args.packages / 'MPL-2.0.txt', licenses / 'Mozilla-CA-MPL-2.0.txt')
shutil.copyfile(trust_file, root / 'usr/share/radio4g-browser/trust-assets.json')
for name in ('bridge.py', 'cdp.py', 'url.py'):
    shutil.copyfile(Path(__file__).with_name(name), root / 'opt/bridge' / name)
(root / 'usr/share/radio4g-browser/packages.json').write_text(json.dumps(packages, indent=2, sort_keys=True) + '\n')
# No setuid/setgid executables in the read-only runtime; userns sandbox required.
for path in root.rglob('*'):
    if path.is_file() and not path.is_symlink():
        os.chmod(path, path.stat().st_mode & 0o777)
print(f'Assembled {len(packages)} verified archives; Chromium binary still to be added: {root}')
