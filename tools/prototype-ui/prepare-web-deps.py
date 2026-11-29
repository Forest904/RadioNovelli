#!/usr/bin/env python3
"""Fetch pinned U15 dependencies to the ignored firmware tree."""
import hashlib
from pathlib import Path
import urllib.request

DEST = Path(__file__).resolve().parents[2] / "firmware/ui-prototype/deps"
FILES = {
    "cJSON-1.7.19.tar.gz": ("https://codeload.github.com/DaveGamble/cJSON/tar.gz/refs/tags/v1.7.19", "7fa616e3046edfa7a28a32d5f9eacfd23f92900fe1f8ccd988c1662f30454562"),
    "MPL-2.0.txt": ("https://www.mozilla.org/media/MPL/2.0/index.txt", "3f3d9e0024b1921b067d6f7f88deb4a60cbe7a78e76c64e3f1d7fc3b779b9d04"),
    "ffmpeg-8.0.3.tar.xz": ("https://ffmpeg.org/releases/ffmpeg-8.0.3.tar.xz", "6136812ea6d4e68bdba27e33c2a94382711cdf4f8602ffef056ff792bd6f9818"),
    "mbedtls-3.6.7.tar.bz2": ("https://github.com/Mbed-TLS/mbedtls/releases/download/mbedtls-3.6.7/mbedtls-3.6.7.tar.bz2", "a7e8bcbec0e6f761b4af24f25677626b35f762f68eef79c08677a363212d11f6"),
    "cacert.pem": ("https://curl.se/ca/cacert-2026-09-25.pem", "a41b5d356aea97a529fe27e0f7316d2f9d946d75927476cf9cf1b90637d00505"),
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
