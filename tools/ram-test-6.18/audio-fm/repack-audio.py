"""Create a separate ram4 audio-fix artifact set; preserve kernel, DTB and /init."""
import argparse
import gzip
import hashlib
import json
from pathlib import Path
import shutil

p = argparse.ArgumentParser()
p.add_argument('original', type=Path)
p.add_argument('tools', type=Path)
p.add_argument('tone', type=Path)
p.add_argument('scale', type=Path)
p.add_argument('scripts', type=Path)
p.add_argument('output', type=Path)
a = p.parse_args()
assert not a.output.exists(), 'Use a new output directory'
manifest = json.loads((a.original / 'manifest.json').read_text())
for name, info in manifest.items():
    assert hashlib.sha256((a.original / name).read_bytes()).hexdigest() == info['sha256']
replacements = {'usr/bin/' + name: (a.tools / name).read_bytes()
                for name in ('tinyplay', 'tinycap', 'tinymix', 'tinypcminfo')}
source = gzip.decompress((a.original / 'initramfs.cpio.gz').read_bytes())
out = bytearray()
pos = 0
seen = set()

def add(header, name, data):
    header = list(header)
    encoded = name.encode() + b'\0'
    header[6], header[11] = len(data), len(encoded)
    out.extend(b'070701' + ''.join(f'{x:08x}' for x in header).encode() + encoded)
    out.extend(b'\0' * (-len(out) % 4))
    out.extend(data)
    out.extend(b'\0' * (-len(out) % 4))

while pos < len(source):
    assert source[pos:pos+6] == b'070701'
    h = [int(source[pos+6+i*8:pos+14+i*8], 16) for i in range(13)]
    name = source[pos+110:pos+110+h[11]-1].decode()
    pos = (pos+110+h[11]+3) & ~3
    data = source[pos:pos+h[6]]
    pos = (pos+h[6]+3) & ~3
    if name == 'TRAILER!!!':
        add([10000, 0o100755, 0, 0, 1, 0, 0, 0, 0, 0, 0, 0, 0],
            'usr/bin/pcm-tone', a.tone.read_bytes())
        add([10001, 0o100755, 0, 0, 1, 0, 0, 0, 0, 0, 0, 0, 0],
            'usr/bin/pcm-scale', a.scale.read_bytes())
        add([10002, 0o100755, 0, 0, 1, 0, 0, 0, 0, 0, 0, 0, 0],
            'usr/bin/speaker-test', (a.scripts / 'speaker-test.sh').read_bytes())
        add([10003, 0o100755, 0, 0, 1, 0, 0, 0, 0, 0, 0, 0, 0],
            'usr/bin/speaker-scale-test', (a.scripts / 'speaker-scale-test.sh').read_bytes())
        add(h, name, data)
        break
    if name in replacements:
        data = replacements[name]
        seen.add(name)
    add(h, name, data)
assert seen == set(replacements)
a.output.mkdir()
for name in ('zImage', 'board.dtb', 'kernel.config'):
    shutil.copyfile(a.original / name, a.output / name)
(a.output / 'initramfs.cpio.gz').write_bytes(gzip.compress(out, mtime=0))
result = {name: {'bytes': (a.output / name).stat().st_size,
                 'sha256': hashlib.sha256((a.output / name).read_bytes()).hexdigest()}
          for name in manifest}
(a.output / 'manifest.json').write_text(json.dumps(result, indent=2) + '\n')
print(json.dumps(result, indent=2))
