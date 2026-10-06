#!/usr/bin/env python3
"""Create deterministic audible fixtures locally. Never discovers or writes a disk."""
import hashlib
import json
from pathlib import Path
import subprocess
import sys

root = Path(sys.argv[1]).resolve()
root.mkdir(parents=True, exist_ok=True)
records = []

def make(relative, codec, rate, channels, seconds=3, extra=()):
    path = root / relative
    path.parent.mkdir(parents=True, exist_ok=True)
    # Distinct low-level left/right tones with a changing note every second.
    signal = "0.15*sin(2*PI*(330+110*floor(mod(t,4)))*t)"
    if channels == 2:
        signal += "|0.15*sin(2*PI*(550+110*floor(mod(t,4)))*t)"
    subprocess.run(["ffmpeg", "-nostdin", "-v", "error", "-y", "-f", "lavfi", "-i",
                    f"aevalsrc='{signal}':s={rate}:d={seconds}", "-c:a", codec,
                    *extra, str(path)], check=True)
    records.append(dict(path=relative, codec=codec, rate=rate, channels=channels,
                        seconds=seconds, sha256=hashlib.sha256(path.read_bytes()).hexdigest()))

make("01-controlli/01-WAV-30s.wav", "pcm_s16le", 48000, 2, 30)
make("01-controlli/02-MP3-CBR-30s.mp3", "libmp3lame", 44100, 2, 30, ("-b:a", "128k"))
make("01-controlli/03-MP3-VBR-30s.mp3", "libmp3lame", 48000, 2, 30, ("-q:a", "4"))
for rate in (8000, 11025, 12000, 16000, 22050, 24000, 32000, 44100, 48000):
    for channels in (1, 2):
        vbr = channels == 2
        make(f"03-MP3/{rate}/mp3-{'VBR' if vbr else 'CBR'}-{rate}-{channels}ch.mp3",
             "libmp3lame", rate, channels, extra=("-q:a", "4") if vbr else ("-b:a", "32k" if rate<32000 else "128k"))
for codec in ("pcm_u8", "pcm_s16le", "pcm_s24le", "pcm_s32le", "pcm_f32le"):
    for rate, channels in ((8000,1),(44100,2),(48000,2),(96000,1)):
        make(f"02-WAV/{codec}/wav-{codec}-{rate}-{channels}ch.wav", codec, rate, channels)
for rate in (22050, 44100):
    make(f"03-MP3/{rate}/mp3-VBR-{rate}-1ch.mp3", "libmp3lame", rate, 1, extra=("-q:a", "4"))
for rate in (32000, 48000):
    make(f"03-MP3/{rate}/mp3-CBR-{rate}-2ch.mp3", "libmp3lame", rate, 2, extra=("-b:a", "128k"))
make("04-omonimi/primo/uguale.wav", "pcm_s16le", 44100, 1)
make("04-omonimi/secondo/uguale.wav", "pcm_s16le", 48000, 2)
make("05-errori/non-supportato-alaw.wav", "pcm_alaw", 8000, 1)
make("05-errori/non-supportato-6ch.wav", "pcm_s16le", 48000, 2, extra=("-ac", "6"))
for name in ("corrotto.wav", "corrotto.mp3"):
    (root / "05-errori" / name).write_bytes(b"not an audio file\n")
source=(root / "01-controlli" / "01-WAV-30s.wav").read_bytes()
(root / "05-errori" / "troncato.wav").write_bytes(source[:len(source)//2])
make("99-fine/zz-fine-elenco.wav", "pcm_s16le", 48000, 2, 5)
(root / "fixtures.json").write_text(json.dumps(records, indent=2)+"\n")
files = sorted(p for p in root.rglob("*") if p.is_file() and p.name != "SHA256SUMS")
(root / "SHA256SUMS").write_text("".join(f"{hashlib.sha256(p.read_bytes()).hexdigest()}  {p.relative_to(root).as_posix()}\n" for p in files))
print(f"Created {len(records)} audio fixtures at {root}")
