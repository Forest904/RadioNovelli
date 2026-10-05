#!/usr/bin/env python3
"""PC-only stream check; does not mark the catalog or radio as verified."""
import argparse
import hashlib
import json
from pathlib import Path
import struct
import subprocess
import time
import wave
import os

parser = argparse.ArgumentParser(description=__doc__)
parser.add_argument("decoder", type=Path)
parser.add_argument("output", type=Path)
parser.add_argument("--catalog", type=Path, default=Path(__file__).resolve().parents[2] / "firmware/ui-prototype/catalog-web/catalog-it.json")
parser.add_argument("--id", default="c74405f4-c260-48f6-9074-88df76c4b18b")
args = parser.parse_args()
station = next(s for s in json.loads(args.catalog.read_text(encoding="utf-8"))["stations"] if s["id"] == args.id)
args.output.mkdir(parents=True, exist_ok=True)
# Host clock is an explicit PC test input, never evidence of radio time/RTC.
trust = args.output.resolve() / "pc-time-trust"
trust.write_text(f"{int(time.time())} {int(time.monotonic())} {Path('/proc/sys/kernel/random/boot_id').read_text().strip()}\n")
env = dict(os.environ, RADIO_WEB_TEST_TIME_FILE=str(trust))
path = args.output / "pc-stream.packets"
with path.open("wb") as data, (args.output / "pc-stream.log").open("wb") as log:
    process = subprocess.Popen([str(args.decoder), station["url"]], stdout=data, stderr=log, env=env)
    try:
        process.wait(timeout=20)
    except subprocess.TimeoutExpired:
        process.terminate()
        process.wait(timeout=3)
raw = path.read_bytes()
offset = 0
pcm = bytearray()
rate = 0
connected = False
while offset + 16 <= len(raw):
    magic, kind, hz, frames = struct.unpack_from("=4I", raw, offset)
    assert magic == 0x55313550 and frames <= 1152
    offset += 16
    if offset + frames*4 > len(raw):
        break
    if kind == 1:
        connected = True
    elif kind == 3:
        assert frames == 0
    else:
        assert kind == 2 and connected and hz in (44100, 48000)
        assert not rate or rate == hz
        rate = hz
        pcm.extend(raw[offset:offset+frames*4])
    offset += frames*4
assert rate and len(pcm) > rate*4
samples = struct.unpack(f"<{len(pcm)//2}h", pcm)
with wave.open(str(args.output / "pc-stream.wav"), "wb") as wav:
    wav.setparams((2, 2, rate, 0, "NONE", "not compressed"))
    wav.writeframes(pcm)
report = dict(station_id=station["id"], name=station["name"], url=station["url"],
              checked_on="PC", device_verified=False, utc=time.strftime("%Y-%m-%dT%H:%M:%SZ", time.gmtime()),
              format="Probed audio to S16_LE stereo", rate=rate, pcm_frames=len(pcm)//4,
              saturated_samples=sum(x in (-32768,32767) for x in samples),
              pcm_seconds=len(pcm)/(rate*4), peak=max(abs(x) for x in samples),
              packets_sha256=hashlib.sha256(raw).hexdigest())
(args.output / "pc-stream.json").write_text(json.dumps(report, indent=2)+"\n", encoding="utf-8")
print(json.dumps(report, indent=2))
