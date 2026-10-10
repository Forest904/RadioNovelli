#!/usr/bin/env python3
"""Check the experiment boundary, baseline preservation and repeatability."""
import argparse
import gzip
import hashlib
import json
from pathlib import Path

def entries(path):
    raw = gzip.decompress(path.read_bytes())
    out = {}
    pos = 0
    while pos < len(raw):
        assert raw[pos:pos + 6] == b'070701'
        h = [int(raw[pos+6+i*8:pos+14+i*8], 16) for i in range(13)]
        name = raw[pos+110:pos+110+h[11]-1].decode()
        pos = (pos + 110 + h[11] + 3) & ~3
        data = raw[pos:pos+h[6]]
        pos = (pos + h[6] + 3) & ~3
        if name == 'TRAILER!!!':
            return out
        out[name] = (h[1], data)
    raise AssertionError('missing cpio trailer')

p = argparse.ArgumentParser()
p.add_argument('baseline', type=Path)
p.add_argument('candidate', type=Path)
p.add_argument('rebuild', type=Path)
a = p.parse_args()
for name in ('kernel.config', 'board.dtb'):
    assert (a.baseline/name).read_bytes() == (a.candidate/name).read_bytes(), name
for name in ('kernel.config', 'board.dtb', 'zImage', 'initramfs.cpio.gz', 'payload.tar', 'ipu-csi.c'):
    assert (a.candidate/name).read_bytes() == (a.rebuild/name).read_bytes(), name
before = entries(a.baseline/'initramfs.cpio.gz')
after = entries(a.candidate/'initramfs.cpio.gz')
changed = sorted(k for k in before.keys() | after.keys() if before.get(k) != after.get(k))
assert changed == ['usr/bin/camera-capture.sh', 'usr/bin/href-export.sh'], changed
module = after['modules/ov5640.ko'][1]
assert b'vermagic=6.18.52-radionovelli-ram6-time32' in module
assert b'intree=Y' in module
source = (a.candidate/'ipu-csi.c').read_text()
assert 'CSI_TESTGEN pass=' not in source
assert 'cfg.hsync_pol ^= href_invert;' in source
assert 'href_invert > 1' in source
assert 'actual != data' in source
# The only hypothesis: constant 10-bit 0x200 through a canonical D[9:2]
# connection predicts all four ram22 order outcomes (not proof of that wiring).
d = 0x200
rot_r2 = (d >> 2) | ((d & 3) << 8)
rot_l2 = ((d << 2) & 0x3ff) | (d >> 8)
rev = int(f'{d:010b}'[::-1], 2)
assert [v >> 2 for v in (d, rot_r2, rot_l2, rev)] == [0x80, 0x20, 0, 0]
# CSI's active-high baseline remains 0; experiment changes bit 1 only.
baseline = 0x04008a00
assert baseline ^ (baseline | (1 << 1)) == 2
print(json.dumps({'result': 'PASS', 'changed_cpio_entries': changed,
                  'ov5640_sha256': hashlib.sha256(module).hexdigest(),
                  'rebuild': 'byte-identical',
                  'ram22_constant_10bit_model': 'conditional match, not physical proof'}, indent=2))
