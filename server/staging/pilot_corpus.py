"""Build an attributed, repeatable pilot and a separate reference index in a new directory."""

import argparse
import hashlib
import json
import sqlite3
import struct
import subprocess
import sys
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parents[1]))
from radio.music import SCHEMA, ingest

SOURCES = {
    "Kevin_MacLeod_-_Vibe_Ace": (
        "6c23aed3dd5aa57f2b1652ecab68d15d9b82ad257f54e639eb2880ca09bc118a",
        "Vibe Ace, Kevin MacLeod, CC BY 3.0",
    ),
    "5703-47212-0000": (
        "a284612b46af0535f7e1873758c4387bb8369f6dbbe192ffdec1f171108f98dd",
        "Ashiel Mystery, Garth Comira, LibriSpeech, CC BY 4.0",
    ),
    "sorohanro_-_solo-trumpet-06": (
        "8374466fd3951d24509da6e799b132a0db0bdeda69d99c69d989a6888d3d727d",
        "Jazz Trumpet Loops, Mihai Sorohan, CC BY 3.0",
    ),
    "Karissa_Hobbs_-_Lets_Go_Fishin": (
        "27b3667c396c1831511aa3c415fcf582b6e8be560cafb844c5b67b76b72c1cb3",
        "Let's Go Fishin', Karissa Hobbs, CC BY 3.0",
    ),
    "Kevin_MacLeod_-_P_I_Tchaikovsky_Dance_of_the_Sugar_Plum_Fairy": (
        "b5c1a3e26310e6618d3c124f458654cd235650fcb9db7d711302644566600484",
        "Dance of the Sugar Plum Fairy, Kevin MacLeod, CC BY 3.0",
    ),
    "Hungarian_Dance_number_5_-_Allegro_in_F_sharp_minor_(string_orchestra)": (
        "919b48aa4cc66a0357d2cd5728664c5ab8f15c4b3469460df4b59470d35d3e49",
        "Hungarian Dance no. 5, US Army Strings, public domain",
    ),
}


def run(*args):
    return subprocess.run(args, check=True, capture_output=True).stdout


def build(folder):
    folder.mkdir(parents=True, exist_ok=False)
    inputs = []
    for name, (sha, credit) in SOURCES.items():
        target = folder / (name + ".ogg")
        base = "https://librosa.org/data/audio/" + name
        run("curl", "-fsS", base + ".ogg", "-o", target)
        if hashlib.sha256(target.read_bytes()).hexdigest() != sha:
            raise ValueError("Source checksum")
        run("curl", "-fsS", base + ".txt", "-o", folder / (name + ".txt"))
        inputs.append(target)
    music, speech, trumpet, fishin, sugar, brahms = inputs
    references = [
        (music, "Vibe Ace", "Kevin MacLeod"),
        (fishin, "Let's Go Fishin'", "Karissa Hobbs"),
        (sugar, "Dance of the Sugar Plum Fairy", "Kevin MacLeod"),
        (brahms, "Hungarian Dance no. 5", "US Army Strings"),
    ]
    db = sqlite3.connect(folder / "music.sqlite3")
    db.executescript(SCHEMA)
    for fid, (source, title, artist) in enumerate(references, 1):
        raw = run(
            "ffmpeg",
            "-v",
            "error",
            "-i",
            source,
            "-f",
            "chromaprint",
            "-fp_format",
            "raw",
            "pipe:1",
        )
        ingest(
            db,
            "fingerprint",
            {"id": fid, "fingerprint": [w for (w,) in struct.iter_unpack("<I", raw)]},
        )
        ingest(db, "track_fingerprint", {"track_id": fid, "fingerprint_id": fid})
        ingest(db, "meta", {"id": fid, "track": title, "artist": artist})
        ingest(db, "track_meta", {"track_id": fid, "meta_id": fid})
    db.commit()
    db.close()
    rows = []

    def add(name, category, args, expected, group, rights):
        run(
            "ffmpeg",
            "-v",
            "error",
            *args,
            "-t",
            "12",
            "-ar",
            "16000",
            "-ac",
            "1",
            "-c:a",
            "pcm_s16le",
            folder / (name + ".wav"),
        )
        rows.append(
            dict(
                file=name + ".wav",
                category=category,
                expected=expected,
                recording_group=group,
                rights=rights,
                split="evaluation",
            )
        )

    target = {"title": "Vibe Ace", "artist": "Kevin MacLeod"}
    credits = [s[1] for s in SOURCES.values()]
    for offset in [4, 18, 32]:
        add(
            "clean" + str(offset),
            "clean_covered",
            ["-ss", str(offset), "-i", music],
            target,
            "vibe",
            credits[0],
        )
    for source, title, artist in references[1:]:
        for offset in [4, 18, 32]:
            add(
                f"{source.stem}-{offset}",
                "clean_covered",
                ["-ss", str(offset), "-i", source],
                dict(title=title, artist=artist),
                source.stem,
                SOURCES[source.stem][1],
            )
    mp3 = folder / "web.mp3"
    run("ffmpeg", "-v", "error", "-i", music, "-c:a", "libmp3lame", "-b:a", "48k", mp3)
    add(
        "transcode",
        "web_simulated",
        ["-ss", "11", "-i", mp3],
        target,
        "vibe",
        credits[0],
    )
    add(
        "filtered",
        "fm_simulated",
        ["-ss", "7", "-i", music, "-af", "highpass=f=150,lowpass=f=6000"],
        target,
        "vibe",
        credits[0],
    )
    add(
        "speech",
        "speech",
        ["-stream_loop", "-1", "-i", speech],
        None,
        "ashiel",
        credits[1],
    )
    add(
        "silence",
        "silence",
        ["-f", "lavfi", "-i", "anullsrc=r=16000:cl=mono"],
        None,
        "silence",
        "Generated silence",
    )
    add(
        "voice_over_music",
        "ad",
        [
            "-ss",
            "8",
            "-i",
            music,
            "-stream_loop",
            "-1",
            "-i",
            speech,
            "-filter_complex",
            "[0:a][1:a]amix=weights='0.65 1'",
        ],
        None,
        "vibe",
        " + ".join(credits[:2]) + "; simulated voice-over",
    )
    add(
        "absent_trumpet",
        "absent",
        ["-stream_loop", "-1", "-i", trumpet],
        None,
        "trumpet",
        credits[2],
    )
    add(
        "jingle",
        "jingle",
        [
            "-f",
            "lavfi",
            "-i",
            "aevalsrc=0.25*sin(2*PI*(380+120*floor(mod(t*4\\,4)))*t):s=16000",
        ],
        None,
        "generated_jingle",
        "Generated four-tone station ident",
    )
    add(
        "tuning_noise",
        "ambiguous",
        ["-f", "lavfi", "-i", "anoisesrc=color=pink:seed=321"],
        None,
        "generated_noise",
        "Generated pink noise",
    )
    rows[-1]["split"] = "tune"
    for row in rows:
        if row["expected"]:
            row["covered"] = True
        elif row["category"] == "absent":
            row["covered"] = False
    (folder / "manifest.json").write_text(json.dumps(rows, indent=2))


if __name__ == "__main__":
    parser = argparse.ArgumentParser()
    parser.add_argument("folder", type=Path)
    build(parser.parse_args().folder)
