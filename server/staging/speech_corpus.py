"""Generate disjoint 10s negatives from the attributed OpenSLR 12 test-clean release."""

import argparse
import hashlib
import json
import subprocess
import tarfile
import wave
from pathlib import Path


def build(archive, folder, count):
    with archive.open("rb") as source:
        if (
            hashlib.file_digest(source, "md5").hexdigest()
            != "32fa31d27d2e1cad72775fee3f4849a9"
        ):
            raise ValueError("Archive differs from the OpenSLR test-clean release")
    folder.mkdir(exist_ok=False, parents=True)
    samples = bytearray()
    chapter = None
    rows = []
    with tarfile.open(archive, "r|gz") as tar:
        for member in tar:
            if not member.isfile() or not member.name.endswith(".flac"):
                continue
            group = Path(member.name).parent.as_posix()
            if group != chapter:
                samples.clear()
                chapter = group
            data = tar.extractfile(member).read()
            decoded = subprocess.run(
                [
                    "ffmpeg",
                    "-v",
                    "error",
                    "-f",
                    "flac",
                    "-i",
                    "pipe:",
                    "-ar",
                    "16000",
                    "-ac",
                    "1",
                    "-f",
                    "s16le",
                    "pipe:",
                ],
                input=data,
                capture_output=True,
                check=True,
            )
            samples.extend(decoded.stdout)
            while len(samples) >= 320000:
                name = f"speech-{len(rows):04d}.wav"
                with wave.open(str(folder / name), "wb") as out:
                    out.setparams((1, 2, 16000, 0, "NONE", ""))
                    out.writeframes(samples[:320000])
                del samples[:320000]
                rows.append(
                    {
                        "file": name,
                        "category": "speech",
                        "recording_group": group,
                        "rights": "LibriSpeech test-clean, Panayotov et al.; LibriVox narrators; CC BY 4.0, https://www.openslr.org/12/; consecutive excerpts concatenated within chapter",
                        "split": "evaluation",
                        "expected": None,
                    }
                )
                if len(rows) == count:
                    (folder / "manifest.json").write_text(json.dumps(rows, indent=2))
                    return
    raise ValueError(f"Insufficient disjoint speech: {len(rows)} clips")


if __name__ == "__main__":
    parser = argparse.ArgumentParser()
    parser.add_argument("archive", type=Path)
    parser.add_argument("folder", type=Path)
    parser.add_argument("--count", type=int, default=1000)
    args = parser.parse_args()
    build(args.archive, args.folder, args.count)
