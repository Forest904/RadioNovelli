"""Compose a RAM microphone candidate on frozen Camera r16. No target writes."""
import argparse
import gzip
import hashlib
import importlib.util
import io
import json
from pathlib import Path
import shutil
import stat
import tarfile
import zlib


def sha(data):
    return hashlib.sha256(data).hexdigest()


def archive(entries):
    output = bytearray()
    for inode, (name, (mode, data, major, minor)) in enumerate(
            list(entries.items()) + [('TRAILER!!!', (0, b'', 0, 0))], 1):
        raw = name.encode() + b'\0'
        fields = [inode, mode, 0, 0, 1, 0, len(data), 0, 0, major, minor, len(raw), 0]
        output.extend(b'070701' + ''.join(f'{v:08x}' for v in fields).encode() + raw)
        output.extend(b'\0' * (-len(output) % 4)); output.extend(data)
        output.extend(b'\0' * (-len(output) % 4))
    return gzip.compress(output, mtime=0)


def main():
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument('--app-build', type=Path, required=True)
    p.add_argument('--kernel', type=Path, help='validated MAX98089 route kernel derivative')
    p.add_argument('--output', type=Path, required=True)
    a = p.parse_args()
    here = Path(__file__).resolve().parent
    repo = here.parents[2]
    base = repo/'firmware/ui-prototype/camera-r16-complete/bundle/c1'
    spec = importlib.util.spec_from_file_location('cpio', here.parent.parent/'packaging/package-persistent.py')
    cpio = importlib.util.module_from_spec(spec); spec.loader.exec_module(cpio)
    assert sha((base/'initramfs.cpio.gz').read_bytes()) == '7bf409cabc6dfab4915582e85c7ac9cc09e6ea4a134e22ce5e10fddf7704b764'
    manifest = json.loads((base/'manifest.json').read_text())
    for name, record in manifest.items():
        data = (base/name).read_bytes()
        assert len(data) == record['bytes'] and sha(data) == record['sha256'], name
    before = cpio.entries(base/'initramfs.cpio.gz'); after = dict(before)
    def put(name, data):
        after[name] = (stat.S_IFREG | 0o755, data, 0, 0)
    put('usr/bin/radio4g-ui', (a.app_build/'radio4g-ui').read_bytes())
    put('usr/bin/radio4g-microphone', (a.app_build/'radio4g-microphone').read_bytes())
    put('usr/bin/radio4g-microphone-export', (here/'export.sh').read_bytes())
    put('usr/bin/radio4g-microphone-check', (here/'check.sh').read_bytes())
    put('usr/bin/radio4g-microphone-lab', b'''#!/bin/sh
set -eu
! grep -q '/dev/mmcblk' /proc/mounts
radio4g-microphone-check
cp /usr/share/radio4g-dab-catalog.tsv /run/dab-catalog.tsv
radio4g-camera-service start --ram
exec radio4g-ui-run "${1:-600}" --fm-real
''')
    a.output.mkdir(parents=True, exist_ok=False)
    ram = a.output/'ram'; ram.mkdir()
    (ram/'initramfs.cpio.gz').write_bytes(archive(after))
    for name in ('zImage','board.dtb','kernel.config'):
        shutil.copyfile(a.kernel if name=='zImage' and a.kernel else base/name, ram/name)
    check = cpio.entries(ram/'initramfs.cpio.gz')
    changed = sorted(k for k in before if before[k] != check.get(k))
    assert changed == ['usr/bin/radio4g-ui'], changed
    assert check['init'] == before['init']
    assert b'CONFIG_COMPAT_32BIT_TIME=y' in (ram/'kernel.config').read_bytes()
    for name in ('usr/bin/radio4g-camera','usr/bin/radio4g-camera-preview','usr/bin/radio4g-bluetooth'):
        assert check[name] == before[name], name
    manifest = {name:dict(bytes=(ram/name).stat().st_size, sha256=sha((ram/name).read_bytes()),
                         uboot_crc32=f'{zlib.crc32((ram/name).read_bytes()):08x}')
                for name in ('zImage','initramfs.cpio.gz','board.dtb','kernel.config')}
    (ram/'manifest.json').write_text(json.dumps(manifest, indent=2)+'\n')
    (a.output/'preservation.json').write_text(json.dumps(dict(
        baseline=str(base.relative_to(repo)), changed=changed, added=sorted(check.keys()-before.keys()),
        unchanged=len(before)-len(changed), hardware_changed=False, live_validated=False,
        kernel_changed=bool(a.kernel), kernel_source=str(a.kernel) if a.kernel else None,
        deployment='RAM trial first; no persistent installation performed or auto-selected',
        persistent_recordings='Implemented only with persistent UI mode; not exercised by RAM launcher'), indent=2)+'\n')
    app = a.output/'app'; app.mkdir()
    for name in ('radio4g-ui','radio4g-microphone'):
        shutil.copyfile(a.app_build/name, app/name)
    for name in ('analyze.py','export.sh','check.sh'):
        shutil.copyfile(here/name, a.output/name)
    source_files = sorted(x for x in (repo/'app').rglob('*')
                          if x.is_file() and '__pycache__' not in x.parts)
    (a.output/'source-sha256.json').write_text(json.dumps(
        {str(x.relative_to(repo)):sha(x.read_bytes()) for x in source_files}, indent=2)+'\n')
    source_tar = io.BytesIO()
    with tarfile.open(fileobj=source_tar, mode='w', format=tarfile.USTAR_FORMAT) as tar:
        for file in source_files:
            data = file.read_bytes(); info = tarfile.TarInfo(str(file.relative_to(repo)))
            info.size=len(data); info.mode=0o644; tar.addfile(info, io.BytesIO(data))
    (a.output/'sources.tar.gz').write_bytes(gzip.compress(source_tar.getvalue(), mtime=0))
    boot = ["setenv bootargs 'console=ttymxc3,115200n8 earlycon rdinit=/init'"]
    for name, address in [('zImage','0x12000000'),('initramfs.cpio.gz','0x12c00000'),('board.dtb','0x18000000')]:
        record = manifest[name]
        boot += [f'# YMODEM {name}: loady {address}', f"crc32 {address} 0x{record['bytes']:x} # expected {record['uboot_crc32']}"]
    boot += [f"bootz 0x12000000 0x12c00000:0x{manifest['initramfs.cpio.gz']['bytes']:x} 0x18000000",
             '# Linux: radio4g-microphone-lab 600']
    (a.output/'boot-ram.txt').write_text('\n'.join(boot)+'\n')
    files = sorted(x for x in a.output.rglob('*') if x.is_file())
    (a.output/'SHA256SUMS').write_text(''.join(f'{sha(x.read_bytes())}  {x.relative_to(a.output).as_posix()}\n' for x in files))
    buf = io.BytesIO()
    with tarfile.open(fileobj=buf, mode='w', format=tarfile.USTAR_FORMAT) as tar:
        for file in sorted(x for x in a.output.rglob('*') if x.is_file()):
            data=file.read_bytes(); info=tarfile.TarInfo(str(file.relative_to(a.output)))
            info.size=len(data); info.mode=0o755 if file.suffix=='.sh' or file.parent.name=='app' else 0o644
            tar.addfile(info,io.BytesIO(data))
    transport = a.output.parent/(a.output.name+'.tar.gz')
    transport.write_bytes(gzip.compress(buf.getvalue(),mtime=0))
    transport.with_suffix(transport.suffix+'.sha256').write_text(f'{sha(transport.read_bytes())}  {transport.name}\n')
    print('PASS offline: r16 preserved except UI; microphone tools added; no deployment')


if __name__ == '__main__':
    main()
