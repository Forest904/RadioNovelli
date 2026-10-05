#!/usr/bin/env python3
"""Fetch pinned U15 dependencies to the ignored firmware tree."""
import hashlib
from pathlib import Path
import urllib.request

DEST = Path(__file__).resolve().parents[2] / "firmware/ui-prototype/deps"
FILES = {
    "minimp3-LICENSE": ("https://raw.githubusercontent.com/lieff/minimp3/ea99364f61c14656440e8d77e9c233ccf3124633/LICENSE", "6a1ee543e5282cd9061881edf462e6fdab181f328da71fc2c9a6950a80e94d01"),
    "minimp3.h": ("https://raw.githubusercontent.com/lieff/minimp3/ea99364f61c14656440e8d77e9c233ccf3124633/minimp3.h", "57e437c5c1f0e8b243885d3929c8973b5e6c778451e0100ab4251d19915cb3ad"),
    "curl-8.18.0.tar.xz": ("https://curl.se/download/curl-8.18.0.tar.xz", "40df79166e74aa20149365e11ee4c798a46ad57c34e4f68fd13100e2c9a91946"),
}
if __name__ == "__main__":
    DEST.mkdir(parents=True, exist_ok=True)
    for name, (url, expected) in FILES.items():
        path = DEST / name
        data = path.read_bytes() if path.exists() else urllib.request.urlopen(url, timeout=60).read()
        if hashlib.sha256(data).hexdigest() != expected:
            raise SystemExit(f"Hash mismatch: {name}")
        if not path.exists():
            path.write_bytes(data)
        print(f"{name}: SHA-256 OK")
