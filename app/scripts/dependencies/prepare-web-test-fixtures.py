#!/usr/bin/env python3
"""Fetch complete, pinned AAC test package for local, noncommercial PC tests.

The package license is retained in its original directory; no fixture is
embedded in the app or redistributed in Git. Run separately from app builds.
"""
import hashlib
import json
from pathlib import Path
import urllib.request
source=Path(__file__).resolve().parents[2]
dest=source.parents[1]/'firmware/ui-prototype/deps'
for name, item in json.loads((source/'tests/fixtures/media-fixtures.json').read_text()).items():
    path=dest/name
    data=path.read_bytes() if path.exists() else urllib.request.urlopen(item['url'],timeout=60).read()
    if hashlib.sha256(data).hexdigest()!=item['sha256']:
        raise SystemExit(f'Hash mismatch: {name}')
    path.parent.mkdir(parents=True,exist_ok=True)
    if not path.exists(): path.write_bytes(data)
    print(f'{name}: SHA-256 OK')
