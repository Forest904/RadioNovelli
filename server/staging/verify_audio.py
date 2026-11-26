"""Evaluate independent WAV queries against an isolated copy of the current AcoustID index."""

import argparse
import hashlib
import json
import os
import secrets
import shutil
import socket
import sqlite3
import subprocess
import sys
import tempfile
import time
from pathlib import Path
from urllib.request import urlopen

from benchmark_music import evaluate

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT))


def run(index, pilot, speech, work):
    import pgserver

    os.environ.update(
        RADIONOVELLI_BUILD_ROOT=str(work),
        RADIO_LOCAL_SQLITE="0",
        RADIO_SECRET_KEY=secrets.token_hex(32),
        DJANGO_SETTINGS_MODULE="radio.settings",
        PGHOST=str(work / "pg"),
        PGUSER="postgres",
        PGDATABASE="postgres",
    )
    pg = pgserver.get_server(work / "pg")
    try:
        import django

        django.setup()
        from django.conf import settings
        from django.core.management import call_command
        from radio.models import Device

        call_command("migrate", verbosity=0)
        tokens = [secrets.token_urlsafe(32) for _ in range(48)]
        Device.objects.bulk_create(
            [Device(digest=hashlib.sha256(t.encode()).hexdigest()) for t in tokens]
        )
        os.environ["RADIO_BENCH_TOKENS"] = " ".join(tokens)
        local = settings.STATE / "music.sqlite3"
        shutil.copyfile(index, local)
        db = sqlite3.connect(local)
        db.execute("ATTACH DATABASE ? AS pilot", (str(pilot / "music.sqlite3"),))
        # Public AcoustID IDs are positive. Keep the known pilot reference isolated.
        with db:
            db.execute(
                "INSERT INTO fingerprint SELECT -id,words FROM pilot.fingerprint"
            )
            db.execute("INSERT INTO anchor SELECT key,-fp,pos FROM pilot.anchor")
            db.execute(
                "INSERT INTO track_fingerprint SELECT -track_id,-fingerprint_id FROM pilot.track_fingerprint"
            )
            db.execute(
                "INSERT INTO meta SELECT -id,title,artist,album,year FROM pilot.meta"
            )
            db.execute(
                "INSERT INTO track_meta SELECT -track_id,-meta_id FROM pilot.track_meta"
            )
        print(
            "Index day/fingerprints",
            db.execute(
                "SELECT max(day),(SELECT count(*) FROM fingerprint) FROM checkpoint"
            ).fetchone(),
            flush=True,
        )
        db.close()
        rows = []
        for folder in [pilot, speech]:
            for row in json.loads((folder / "manifest.json").read_text()):
                row["file"] = str((folder / row["file"]).resolve())
                rows.append(row)
        manifest = work / "manifest.json"
        manifest.write_text(json.dumps(rows))
        with socket.socket() as sock:
            sock.bind(("127.0.0.1", 0))
            port = sock.getsockname()[1]
        base = f"http://127.0.0.1:{port}"
        with (work / "operations.log").open("w") as log:
            process = subprocess.Popen(
                [
                    str(Path(sys.executable).parent / "gunicorn"),
                    "--workers",
                    "4",
                    "--bind",
                    f"127.0.0.1:{port}",
                    "radio.wsgi:application",
                ],
                cwd=ROOT,
                stderr=log,
            )
            try:
                for _ in range(100):
                    try:
                        with urlopen(base + "/health/music", timeout=1) as response:
                            if response.status == 200:
                                break
                    except OSError:
                        time.sleep(0.1)
                else:
                    raise RuntimeError("Audio service did not become ready")
                return evaluate(manifest, base, "evaluation")
            finally:
                process.terminate()
                process.wait()
    finally:
        pg.cleanup()


if __name__ == "__main__":
    parser = argparse.ArgumentParser()
    for name in ["index", "pilot", "speech"]:
        parser.add_argument(name, type=Path)
    args = parser.parse_args()
    with tempfile.TemporaryDirectory(
        dir=os.environ["RADIONOVELLI_BUILD_ROOT"]
    ) as folder:
        passed = run(args.index, args.pilot, args.speech, Path(folder))
    raise SystemExit(0 if passed else 1)
