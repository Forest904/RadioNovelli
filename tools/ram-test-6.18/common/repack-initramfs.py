"""Clone an existing RAM-only newc initramfs and add diagnostic files."""
import argparse
import gzip
import hashlib
import json
import pathlib
import stat
import tarfile
import zlib

p = argparse.ArgumentParser()
p.add_argument('--base', type=pathlib.Path, required=True)
p.add_argument('--payload-dir', type=pathlib.Path, required=True)
p.add_argument('--output', type=pathlib.Path, required=True)
p.add_argument('--kernel-build', type=pathlib.Path,
               help='optional fresh kernel build tree; defaults to the base artifact directory')
p.add_argument('--board-dtb', type=pathlib.Path,
               help='optional validated DTB override when the hypothesis does not change DT')
a = p.parse_args()

base_dir = a.base.parent
data = gzip.decompress(a.base.read_bytes())
pos = 0
entries = []
while pos < len(data):
    if data[pos:pos + 6] != b'070701':
        raise ValueError(f'not newc at offset {pos}')
    h = [int(data[pos + 6 + i * 8:pos + 14 + i * 8], 16) for i in range(13)]
    name = data[pos + 110:pos + 110 + h[11] - 1].decode().removeprefix('./')
    pos = (pos + 110 + h[11] + 3) & ~3
    content = data[pos:pos + h[6]]
    pos = (pos + h[6] + 3) & ~3
    if name == 'TRAILER!!!':
        break
    entries.append((name, h[1], content, h[9], h[10]))

replacements = {}
for entry in sorted(a.payload_dir.rglob('*')):
    name = entry.relative_to(a.payload_dir).as_posix()
    if entry.is_dir():
        replacements[name] = (stat.S_IFDIR | 0o755, b'', 0, 0)
    elif entry.is_file():
        executable = (name == 'init' or
                      name.startswith(('usr/bin/', 'system/bin/'))) and not name.endswith('.txt')
        replacements[name] = (stat.S_IFREG | (0o755 if executable else 0o644), entry.read_bytes(), 0, 0)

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

seen = set()
for name, mode, content, major, minor in entries:
    if name in replacements:
        mode, content, major, minor = replacements[name]
        seen.add(name)
    add(name, mode, content, major, minor)
for name, (mode, content, major, minor) in replacements.items():
    if name not in seen:
        add(name, mode, content, major, minor)
add('TRAILER!!!', 0)

a.output.mkdir(parents=True, exist_ok=True)
(a.output / 'initramfs.cpio.gz').write_bytes(gzip.compress(archive, compresslevel=9, mtime=0))
kernel_sources = {
    'zImage': a.kernel_build / 'arch/arm/boot/zImage',
    'board.dtb': a.kernel_build / 'arch/arm/boot/dts/nxp/imx/imx6dl-radionovelli-ram.dtb',
    'kernel.config': a.kernel_build / '.config',
} if a.kernel_build else {name: base_dir / name for name in ['zImage', 'board.dtb', 'kernel.config']}
if a.board_dtb:
    kernel_sources['board.dtb'] = a.board_dtb
for name, source in kernel_sources.items():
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
        info.uid = info.gid = info.mtime = 0
        info.uname = info.gname = ''
        info.mode = 0o644
        with (a.output / name).open('rb') as f:
            tf.addfile(info, f)
print(json.dumps(manifest, indent=2))
