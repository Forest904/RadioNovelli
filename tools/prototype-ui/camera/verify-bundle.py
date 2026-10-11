"""Verify two complete offline packages and write a deterministic C2 transport."""
import argparse
import gzip
import hashlib
import io
import json
from pathlib import Path
import tarfile
import zlib

p=argparse.ArgumentParser()
p.add_argument('bundle',type=Path)
p.add_argument('reproduction',type=Path)
a=p.parse_args()
sha=lambda data:hashlib.sha256(data).hexdigest()
for mode in ('c1','c2'):
    root=a.bundle/mode
    for line in (root/'SHA256SUMS').read_text().splitlines():
        expected,name=line.split('  ',1)
        assert sha((root/name).read_bytes())==expected,name
    for name,record in json.loads((root/'manifest.json').read_text()).items():
        data=(root/name).read_bytes()
        assert len(data)==record['bytes'] and sha(data)==record['sha256'],name
        assert f'{zlib.crc32(data):08x}'==record['uboot_crc32'],name
    for item in root.iterdir():
        if item.is_file(): assert item.read_bytes()==(a.reproduction/mode/item.name).read_bytes(),item
buffer=io.BytesIO()
with tarfile.open(fileobj=buffer,mode='w',format=tarfile.USTAR_FORMAT) as archive:
    for item in sorted((a.bundle/'c2').iterdir()):
        if not item.is_file(): continue
        data=item.read_bytes(); info=tarfile.TarInfo('c2/'+item.name)
        info.size=len(data); info.mode=0o755 if item.suffix=='.sh' or item.name=='radio4g-ui' else 0o644
        archive.addfile(info,io.BytesIO(data))
output=a.bundle/'c2-transfer.tar.gz'
output.write_bytes(gzip.compress(buffer.getvalue(),mtime=0))
(a.bundle/'TRANSFER-SHA256SUMS').write_text(f'{sha(output.read_bytes())}  {output.name}\n')
print(json.dumps(dict(reproduced=['c1','c2'],transfer=str(output),bytes=output.stat().st_size,sha256=sha(output.read_bytes())),indent=2))
