#!/usr/bin/env python3
import json
from pathlib import Path
import struct
import subprocess
import sys

probe, directory = sys.argv[1:3]
arm = sys.argv[3:] == ["--arm"]
root = Path(directory)
fixtures = json.loads((root / "fixtures.json").read_text())

def decode(path, seek):
    if arm:
        with path.open("rb") as source:
            result = subprocess.run(["qemu-arm", probe, "--sd-decode", str(source.fileno()), str(seek*48000)],
                                    pass_fds=(source.fileno(),), capture_output=True, timeout=45)
    else:
        result = subprocess.run([probe, str(path), str(seek)], capture_output=True, timeout=30)
    data = result.stdout
    packets, pcm = [], bytearray()
    while data:
        assert len(data) >= 16, "partial packet"
        magic, kind, rate, frames = struct.unpack("=IIII", data[:16])
        assert magic == 0x55313550 and frames <= 1152
        assert len(data) >= 16+frames*4
        packets.append((kind, rate, frames))
        if kind == 2:
            assert rate == 48000
            pcm += data[16:16+frames*4]
        data = data[16+frames*4:]
    return result, packets, bytes(pcm)

for fixture in fixtures:
    path = root / fixture['path']
    result, packets, pcm = decode(path, 0)
    if "non-supportato" in fixture['path']:
        assert result.returncode != 0 and packets[-1][0] == 3, fixture
        continue
    assert result.returncode == 0 and packets[-1][0] == 11, (fixture, result.stderr)
    actual = len(pcm)/4/48000
    assert abs(actual-fixture['seconds']) < .12, (fixture, actual)
    assert any(pcm), fixture
    second, _, sought = decode(path, 1)
    assert second.returncode == 0 and sought == pcm[48000*4:], fixture
    print(f"PASS {fixture['path']} frames={len(pcm)//4} duration={actual:.5f} exact_seek=1")
for name in ("corrotto.wav", "corrotto.mp3"):
    result, packets, _ = decode(root/"05-errori"/name, 0)
    assert result.returncode != 0 and packets[-1][0] == 3
truncated=root/"05-errori"/"troncato.wav"
result, packets, _=decode(truncated,0)
assert result.returncode != 0 and packets[-1][0]==3, "Truncated WAV must report an error"
print("SD_MEDIA_PASS: real pinned decoder, formats, CBR/VBR, mono/stereo, duration, exact seek, EOF, errors")
