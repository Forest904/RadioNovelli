"""Overlay video tools onto the hash-verified ram11l initramfs, preserving boot files."""
import gzip
import hashlib
import json
from pathlib import Path
import shutil
import sys
import zlib

base, binaries, output = map(Path, sys.argv[1:])
tools = Path(__file__).resolve().parents[1]
manifest = json.loads((base / 'manifest.json').read_text())
for name, info in manifest.items():
    data = (base / name).read_bytes()
    assert len(data) == info['bytes']
    assert hashlib.sha256(data).hexdigest() == info['sha256'], name
assert not output.exists(), 'Preserve existing artifact directories'
replacements = {
    'usr/bin/t4b-fm-smoke': (binaries / 't4b-fm-smoke').read_bytes(),
    'usr/bin/cd-audio-pcm': (binaries / 'cd-audio-pcm').read_bytes(),
    'usr/bin/speaker-knob': (binaries / 'speaker-knob').read_bytes(),
    'usr/bin/fm-video-test.sh': (tools / 'audio-fm/fm-video-test.sh').read_bytes(),
}
for name in ('cd-audio-play.sh', 'cd-audio-dry-run.sh', 'cd-audio-export.sh'):
    replacements['usr/bin/' + name] = (tools / 'storage-media' / name).read_bytes().replace(b'\r\n', b'\n')
source = gzip.decompress((base / 'initramfs.cpio.gz').read_bytes())
result = bytearray()
pos = 0
seen = set()

def add(h, name, data):
    h = list(h)
    encoded = name.encode() + b'\0'
    h[6], h[11] = len(data), len(encoded)
    result.extend(b'070701' + ''.join(f'{v:08x}' for v in h).encode() + encoded)
    result.extend(b'\0' * (-len(result) % 4))
    result.extend(data)
    result.extend(b'\0' * (-len(result) % 4))

while pos < len(source):
    assert source[pos:pos+6] == b'070701'
    h = [int(source[pos+6+i*8:pos+14+i*8], 16) for i in range(13)]
    name = source[pos+110:pos+110+h[11]-1].decode()
    pos = (pos+110+h[11]+3) & ~3
    data = source[pos:pos+h[6]]
    pos = (pos+h[6]+3) & ~3
    if name == 'TRAILER!!!':
        for i, key in enumerate(sorted(replacements.keys() - seen)):
            add([20000+i, 0o100755, 0, 0, 1, 0, 0, 0, 0, 0, 0, 0, 0], key, replacements[key])
        add(h, name, data)
        break
    if name.removeprefix('./') in replacements:
        key = name.removeprefix('./')
        data = replacements[key]
        seen.add(key)
    add(h, name, data)
else:
    raise ValueError('Missing cpio trailer')
output.mkdir(parents=True)
for name in ('zImage', 'board.dtb', 'kernel.config'):
    shutil.copyfile(base / name, output / name)
(output / 'initramfs.cpio.gz').write_bytes(gzip.compress(result, mtime=0))
new = {}
for name in manifest:
    data = (output / name).read_bytes()
    new[name] = dict(bytes=len(data), sha256=hashlib.sha256(data).hexdigest(),
                     crc32=f'{zlib.crc32(data):08x}')
(output / 'manifest.json').write_text(json.dumps(new, indent=2) + '\n')
print(json.dumps(new, indent=2))
