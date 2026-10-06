"""Verify RTC-only DT changes and unchanged persistent initramfs; emit hashes."""
import hashlib
import json
from pathlib import Path
import subprocess
import sys
import zlib

base, system, dest = map(Path, sys.argv[1:])
rtc = '/soc/bus@2100000/i2c@21a0000/rtc@51'

def tree(path, node='/'):
    def get(*args):
        return subprocess.check_output(['fdtget', *args, str(path), node], text=True).split()
    result = {node: {p: subprocess.check_output(
        ['fdtget', '-t', 'bx', str(path), node, p], text=True).strip() for p in get('-p')}}
    for child in get('-l'):
        result.update(tree(path, node.rstrip('/') + '/' + child))
    return result

a, b = tree(base / 'board.dtb'), tree(dest / 'board.dtb')
assert set(b) - set(a) == {rtc}
assert not set(a) - set(b)
assert set(b[rtc]) == {'compatible', 'reg'}
assert subprocess.check_output(['fdtget', '-t', 's', str(dest/'board.dtb'), rtc, 'compatible'], text=True).strip() == 'nxp,pcf85063'
assert subprocess.check_output(['fdtget', '-t', 'x', str(dest/'board.dtb'), rtc, 'reg'], text=True).strip() == '51'
assert subprocess.check_output(['fdtget', '-t', 's', str(dest/'board.dtb'), '/aliases', 'rtc0'], text=True).strip() == rtc
del b[rtc]
del b['/aliases']['rtc0']
assert a == b, 'Non-RTC DT properties changed'
assert (dest/'initramfs.cpio.gz').read_bytes() == (system/'initramfs.cpio.gz').read_bytes()
manifest = {}
for name in ('zImage', 'board.dtb', 'kernel.config', 'initramfs.cpio.gz'):
    data = (dest/name).read_bytes()
    manifest[name] = dict(bytes=len(data), sha256=hashlib.sha256(data).hexdigest(),
                          uboot_crc32=f'{zlib.crc32(data):08x}')
(dest/'manifest.json').write_text(json.dumps(manifest, indent=2)+'\n')
(dest/'SHA256SUMS').write_text(''.join(f'{m["sha256"]}  {n}\n' for n,m in manifest.items()))
print('PASS: only RTC node/alias changed; U28a initramfs byte-identical. Live boot NOT validated.')
