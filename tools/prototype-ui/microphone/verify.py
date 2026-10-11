"""Verify bundle manifests, byte reproducibility and the serial export parser."""
import argparse
import base64
import gzip
import hashlib
import json
from pathlib import Path
import subprocess
import sys
import tempfile
import zlib


def main():
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument('bundle',type=Path)
    p.add_argument('reproduction',type=Path)
    a=p.parse_args()
    for line in (a.bundle/'SHA256SUMS').read_text().splitlines():
        expected,name=line.split('  ',1)
        data=(a.bundle/name).read_bytes()
        assert hashlib.sha256(data).hexdigest()==expected,name
        assert data==(a.reproduction/name).read_bytes(),('reproduction',name)
    for name,record in json.loads((a.bundle/'ram/manifest.json').read_text()).items():
        data=(a.bundle/'ram'/name).read_bytes()
        assert len(data)==record['bytes'] and f'{zlib.crc32(data):08x}'==record['uboot_crc32']
    repo=Path(__file__).resolve().parents[3]
    historical=repo/'firmware/evidence/serial/2026-09-22T-microphone-bringup/microphone.wav'
    data=historical.read_bytes(); expected=hashlib.sha256(data).hexdigest()
    assert expected=='774a5b91fb2c4c8ac9eaf0e6768aa33b5acae008f05630bca66c0925ab32ee97'
    # Synthetic SERIAL ENVELOPE around a historical real sample: no new live test.
    name='m000001-s1-g0-f0.wav'
    text=f'MIC_EXPORT_BEGIN {name} {expected} {len(data)}\n'+base64.encodebytes(gzip.compress(data,mtime=0)).decode()+f'\nMIC_EXPORT_END {name}\n'
    with tempfile.TemporaryDirectory() as temp:
        root=Path(temp); capture=root/'synthetic-envelope.log'; capture.write_text(text)
        subprocess.run([sys.executable,str(a.bundle/'analyze.py'),str(capture),str(root/'decoded'),'--serial-name',name],check=True,stdout=subprocess.DEVNULL)
        assert (root/'decoded/original.wav').read_bytes()==data
        bad=text.replace(expected,'0'*64); capture.write_text(bad)
        result=subprocess.run([sys.executable,str(a.bundle/'analyze.py'),str(capture),str(root/'bad'),'--serial-name',name],stdout=subprocess.DEVNULL,stderr=subprocess.DEVNULL)
        assert result.returncode!=0 and not (root/'bad').exists()
    print('PASS manifests, CRC, complete byte-identical packages, parser round-trip and rejection of wrong target hash; no live audio')


if __name__=='__main__':
    main()
