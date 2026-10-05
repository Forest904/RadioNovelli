#!/usr/bin/env python3
"""Bind static libraries to pinned inputs and the exact build/patch recipe."""
import hashlib
import json
from pathlib import Path
import sys
mode, prefix = sys.argv[1], Path(sys.argv[2])
source=Path(__file__).resolve().parent
def digest(p): return hashlib.sha256(p.read_bytes()).hexdigest()
recipe={name:digest(source/name) for name in ('build-web-media.sh','patch-web-ffmpeg.py','web-media-manifest.py')}
libraries={p.relative_to(prefix).as_posix():digest(p) for p in sorted((prefix/'lib').glob('*.a'))}
manifest={'recipe':recipe,'libraries':libraries,'configuration':digest(prefix/'config_components.h')}
path=prefix/'radio4g-media.json'
if mode=='create': path.write_text(json.dumps(manifest,indent=2)+'\n')
elif mode=='verify':
    if json.loads(path.read_text())!=manifest: raise SystemExit('Stale or modified media build: rerun build-web-media.sh')
else: raise SystemExit('create or verify required')
