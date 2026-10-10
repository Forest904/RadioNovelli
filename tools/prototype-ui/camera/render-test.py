"""Render all six ram24 frames through the production converter and LVGL."""
import argparse
import json
import os
from pathlib import Path
import subprocess
import hashlib
import struct

p=argparse.ArgumentParser()
p.add_argument('build',type=Path)
p.add_argument('evidence',type=Path)
p.add_argument('output',type=Path)
a=p.parse_args(); a.output.mkdir(parents=True,exist_ok=True)
results=[]
for raw in sorted(a.evidence.glob('*.uyvy')):
    dest=a.output/raw.stem; dest.mkdir(exist_ok=True)
    converted=dest/'rgb565.raw'
    subprocess.run([str(a.build/'camera-image-probe'),str(raw),str(converted)],check=True)
    source=raw.read_bytes(); pixels=converted.read_bytes(); assert len(source)==len(pixels)==614400
    # Independent floating-point BT.601 limited reference, allowing fixed-point rounding.
    maximum=0
    for offset in range(0,len(source),4):
        u,y0,v,y1=source[offset:offset+4]; u-=128; v-=128
        for i,y in enumerate((y0,y1)):
            rgb=(1.164383*(y-16)+1.596027*v,1.164383*(y-16)-.391762*u-.812968*v,1.164383*(y-16)+2.017232*u)
            value=struct.unpack_from('<H',pixels,offset+i*2)[0]
            actual=((value>>11)*8,((value>>5)&63)*4,(value&31)*8)
            for expected,observed,step in zip(rgb,actual,(8,4,8)):
                difference=abs(max(0,min(255,expected))-observed)
                assert difference<=step+1,(raw.name,offset,difference)
                maximum=max(maximum,difference)
    env=dict(os.environ,SDL_VIDEODRIVER='dummy',RADIO_CAMERA_FIXTURE=str(raw))
    subprocess.run([str(a.build/'radio4g-sim'),'--camera-test',str(dest)],env=env,check=True)
    results.append(dict(raw=raw.name,sha256=hashlib.sha256(source).hexdigest(),max_quantization_error=maximum))
assert len(results)==6
(a.output/'verification.json').write_text(json.dumps(results,indent=2)+'\n')
print('PASS: six real RAWs, independent color reference, LVGL preview/gallery/1:1/details')
