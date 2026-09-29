"""Package selected, hash-checked rescue userspace in a new inert initramfs."""
import argparse
import gzip
import hashlib
import json
import os
import pathlib
import stat
import tarfile
import zlib

p = argparse.ArgumentParser()
p.add_argument('--rescue', type=pathlib.Path, required=True)
p.add_argument('--build', type=pathlib.Path, required=True)
p.add_argument('--output', type=pathlib.Path, required=True)
p.add_argument('--extras', type=pathlib.Path)
a = p.parse_args()
base_hash = hashlib.sha256(a.rescue.read_bytes()).hexdigest()
# Accept the original audited rescue archive or byte-identified qualified RAM
# derivatives.  Only the four entries listed below are imported.
assert base_hash in {
    '709ba0290fba022e7590c6ab4ddaac3dcc05e1213586add62ff6189f96a4f400',
    'b694bafbef08db2b1c4a1da19fee0b35e31bc220e97699fcd5fd605ce54b4f0a',
    '2b2e452a26ad67f58157712bd6e5e2772bcd93b7e47ad465d6553c1d6accae43',
}
data = gzip.decompress(a.rescue.read_bytes())
pos = 0
original = {}
while pos < len(data):
    assert data[pos:pos + 6] == b'070701'
    h = [int(data[pos + 6 + i * 8:pos + 14 + i * 8], 16) for i in range(13)]
    name = data[pos + 110:pos + 110 + h[11] - 1].decode().removeprefix('./')
    pos = (pos + 110 + h[11] + 3) & ~3
    content = data[pos:pos + h[6]]
    pos = (pos + h[6] + 3) & ~3
    if name == 'TRAILER!!!':
        break
    original[name] = (h[1], content)

archive = bytearray()
inode = 0
def add(name, mode, content=b'', major=0, minor=0):
    global inode
    inode += 1
    rawname = name.encode() + b'\0'
    fields = [inode, mode, 0, 0, 1, 0, len(content), 0, 0, major, minor, len(rawname), 0]
    archive.extend(b'070701' + ''.join(f'{v:08x}' for v in fields).encode() + rawname)
    archive.extend(b'\0' * (-len(archive) % 4))
    archive.extend(content)
    archive.extend(b'\0' * (-len(archive) % 4))

for name in ['bin', 'sbin', 'usr', 'usr/bin', 'usr/sbin', 'lib', 'dev', 'proc', 'sys', 'tmp', 'run', 'root', 'modules']:
    add(name, stat.S_IFDIR | 0o755)
for name in ['bin/busybox', 'lib/libc.so', 'lib/ld-musl-armhf.so.1', 'usr/sbin/kexec']:
    # An extras tree may deliberately provide one unified newer musl runtime.
    # Do not emit a duplicate pathname before that replacement.
    if a.extras and os.path.lexists(a.extras / name):
        continue
    mode, content = original[name]
    add(name, mode & ~0o6000, content)
add('bin/sh', stat.S_IFLNK | 0o777, b'busybox')
add('dev/console', stat.S_IFCHR | 0o600, major=5, minor=1)
add('dev/null', stat.S_IFCHR | 0o666, major=1, minor=3)
add('init', stat.S_IFREG | 0o755, pathlib.Path(__file__).with_name('init').read_bytes().replace(b'\r\n', b'\n'))
for ko in sorted(a.build.glob('drivers/net/wireless/ti/**/*.ko')):
    add('modules/' + ko.name, stat.S_IFREG | 0o644, ko.read_bytes())
for ko in sorted(a.build.glob('drivers/media/i2c/ov5640.ko')):
    add('modules/' + ko.name, stat.S_IFREG | 0o644, ko.read_bytes())
if a.extras:
    for entry in sorted(a.extras.rglob('*')):
        name = entry.relative_to(a.extras).as_posix()
        # /init is authoritative above: extras may carry a module-local copy,
        # but appending it again would replace its executable mode in the cpio.
        if name == 'init':
            continue
        source_mode = entry.lstat().st_mode
        if stat.S_ISLNK(source_mode):
            add(name, stat.S_IFLNK | 0o777, os.readlink(entry).encode())
        elif stat.S_ISDIR(source_mode):
            if name not in ['usr', 'usr/bin', 'lib']:
                add(name, stat.S_IFDIR | stat.S_IMODE(source_mode))
        else:
            # Preserve executable bits for ELF interpreters and helpers outside
            # usr/bin.  Strip set-id bits because the RAM image runs as root.
            if name == 'lib/ld-musl-armhf.so.1':
                assert source_mode & 0o111, 'musl ELF interpreter is not executable'
            add(name, stat.S_IFREG | (stat.S_IMODE(source_mode) & ~0o6000),
                entry.read_bytes())
add('TRAILER!!!', 0)
a.output.mkdir(parents=True, exist_ok=True)
(a.output / 'initramfs.cpio.gz').write_bytes(gzip.compress(archive, compresslevel=9, mtime=0))
for source, name in [(a.build / 'arch/arm/boot/zImage', 'zImage'), (a.build / 'arch/arm/boot/dts/nxp/imx/imx6dl-radionovelli-ram.dtb', 'board.dtb'), (a.build / '.config', 'kernel.config')]:
    (a.output / name).write_bytes(source.read_bytes())
manifest = {name: {'bytes': (a.output / name).stat().st_size,
                   'boot_size': f'0x{(a.output / name).stat().st_size:08x}',
                   'uboot_crc32': f'{zlib.crc32((a.output / name).read_bytes()):08x}',
                   'sha256': hashlib.sha256((a.output / name).read_bytes()).hexdigest()}
            for name in ['zImage', 'board.dtb', 'initramfs.cpio.gz', 'kernel.config']}
(a.output / 'manifest.json').write_text(json.dumps(manifest, indent=2) + '\n')
with tarfile.open(a.output / 'payload.tar', 'w', format=tarfile.USTAR_FORMAT) as tf:
    for name in ['zImage', 'board.dtb', 'initramfs.cpio.gz', 'manifest.json']:
        info = tf.gettarinfo(str(a.output / name), arcname=name)
        # Do not inherit host filesystem permissions (NTFS/DrvFS and ext4
        # expose different defaults for the same regular file).
        info.mode = 0o644
        info.uid = info.gid = info.mtime = 0
        info.uname = info.gname = ''
        with (a.output / name).open('rb') as f:
            tf.addfile(info, f)
print(json.dumps(manifest, indent=2))
