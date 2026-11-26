"""Local staging drill with disposable databases. Requires pgserver in the test venv."""

import argparse
import hashlib
import json
import os
import secrets
import sqlite3
import subprocess
import sys
import tempfile
import time
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT))


def check(stage, bundle):
    import django

    django.setup()
    import base64

    from cryptography.hazmat.primitives.asymmetric.ed25519 import (
        Ed25519PrivateKey,
        Ed25519PublicKey,
    )
    from django.conf import settings
    from django.core.management import call_command
    from django.test import Client
    from radio.catalog import encode, publish
    from radio.models import Device, Publication
    from radio.music import SCHEMA, extract, ingest
    from radio.tests import clip

    token = "staging-drill"
    if stage == "promoted":
        call_command("migrate", verbosity=0)
        staging = Path(os.environ["TRUST"]).parent / "seed/server"
        os.environ["RADIO_RELEASE_PUBLIC_KEY"] = (
            Path(os.environ["TRUST"]).read_bytes().hex()
        )
        call_command(
            "publish_release", bundle, staging / "drill.json", staging / "drill.sig"
        )
        call_command("verify_release", staging / "drill.json", staging / "drill.sig")
        assert Publication.objects.get().rollout_percent == 0
        return
    if stage == "seed":
        call_command("migrate", verbosity=0)
        call_command("import_stations", ROOT / "staging/stations-it.json")
        publish("fm")
        publish("web")
        Device.objects.create(digest=hashlib.sha256(token.encode()).hexdigest())
        key = Ed25519PrivateKey.generate()
        public = key.public_key().public_bytes_raw()
        trust = Path(os.environ["TRUST"])
        trust.write_bytes(public)
        os.environ["RADIO_RELEASE_PUBLIC_KEY"] = public.hex()
        with bundle.open("rb") as f:
            sha = hashlib.file_digest(f, "sha256").hexdigest()
        payload = encode(
            {
                "schema": 1,
                "model": "pilot",
                "kind": "app",
                "version": "2",
                "from_versions": ["1"],
                "notes": "offline drill",
                "bundle": {
                    "url": "/artifacts/" + sha,
                    "size": bundle.stat().st_size,
                    "sha256": sha,
                },
            }
        )
        manifest = settings.STATE / "drill.json"
        signature = settings.STATE / "drill.sig"
        manifest.write_bytes(payload)
        signature.write_bytes(key.sign(payload))
        for _ in range(2):
            call_command("publish_release", bundle, manifest, signature)
        pub = Publication.objects.get(kind="release")
        pub.rollout_percent = 100
        pub.save()
        db = sqlite3.connect(settings.STATE / "music.sqlite3")
        db.executescript(SCHEMA)
        ingest(db, "fingerprint", {"id": 1, "fingerprint": extract(clip())})
        ingest(db, "meta", {"id": 2, "track": "Drill", "artist": "Radio4G"})
        ingest(db, "track_meta", {"track_id": 3, "meta_id": 2})
        ingest(db, "track_fingerprint", {"track_id": 3, "fingerprint_id": 1})
        db.execute("INSERT INTO checkpoint VALUES ('2026-10-01')")
        db.commit()
        db.close()
    client = Client(HTTP_HOST="localhost")
    args = {"schema": 1, "model": "pilot", "app": "1"}
    sync = client.get("/api/v1/sync", args).json()
    for info in sync["catalogs"].values():
        data = client.get(info["url"]).content
        assert (
            hashlib.sha256(data).hexdigest() == info["sha256"]
            and json.loads(data)["stations"]
        )
    env = client.get(sync["release"]["url"]).json()
    payload = base64.b64decode(env["payload"])
    Ed25519PublicKey.from_public_bytes(Path(os.environ["TRUST"]).read_bytes()).verify(
        base64.b64decode(env["signature"]), payload
    )
    info = json.loads(payload)["bundle"]

    def download(_):
        from django.db import connections

        try:
            res = Client(HTTP_HOST="localhost").get(info["url"])
            sha = hashlib.sha256()
            for block in res.streaming_content:
                sha.update(block)
            res.close()
            return sha.hexdigest()
        finally:
            connections.close_all()

    start = time.monotonic()
    with ThreadPoolExecutor(4) as pool:
        assert list(pool.map(download, range(4))) == [info["sha256"]] * 4
    print(
        stage,
        "bytes",
        info["size"],
        "four_downloads_s",
        round(time.monotonic() - start, 3),
        flush=True,
    )
    assert (
        client.post(
            "/api/v1/music/recognize",
            clip(),
            "audio/wav",
            HTTP_AUTHORIZATION="Bearer " + token,
        ).json()["title"]
        == "Drill"
    )
    if stage == "restored":
        Publication.objects.filter(kind="release").update(rollout_percent=0)
        assert "release" not in client.get("/api/v1/sync", args).json()


def verify_proxy(work, env, binary):
    import socket
    from urllib.error import HTTPError
    from urllib.request import urlopen

    with socket.socket() as sock:
        sock.bind(("127.0.0.1", 0))
        port = sock.getsockname()[1]
    backend = work / "backend.sock"
    bundles = Path(env["RADIONOVELLI_BUILD_ROOT"]) / "server/bundles"
    location = (
        (ROOT / "staging/bundles.nginx.conf")
        .read_text()
        .replace("/var/lib/radio4g/server/bundles/", str(bundles) + "/")
    )
    config = work / "nginx.conf"
    config.write_text(f"""daemon off;
error_log stderr warn;
pid {work}/nginx.pid;
events {{}}
http {{
access_log off;
client_body_temp_path {work}/client;
proxy_temp_path {work}/proxy;
fastcgi_temp_path {work}/fastcgi;
uwsgi_temp_path {work}/uwsgi;
scgi_temp_path {work}/scgi;
server {{
listen 127.0.0.1:{port};
{location}
location / {{ proxy_set_header Host localhost; proxy_pass http://unix:{backend}; }}
}}
}}
""")
    gunicorn = subprocess.Popen(
        [
            str(Path(sys.executable).parent / "gunicorn"),
            "--bind",
            "unix:" + str(backend),
            "radio.wsgi:application",
        ],
        cwd=ROOT,
        env=dict(env, RADIO_ACCEL_BUNDLES="1"),
    )
    try:
        nginx = subprocess.Popen([binary, "-p", str(work), "-c", str(config)])
        try:
            base = f"http://127.0.0.1:{port}"
            for _ in range(100):
                try:
                    with urlopen(base + "/health/sync", timeout=1) as r:
                        if r.status == 200:
                            break
                except OSError:
                    time.sleep(0.05)
            else:
                raise RuntimeError("Proxy readiness timeout")
            digest = next(bundles.iterdir()).name

            def download(_):
                with urlopen(base + "/artifacts/" + digest, timeout=10) as r:
                    return hashlib.file_digest(r, "sha256").hexdigest()

            start = time.monotonic()
            with ThreadPoolExecutor(4) as pool:
                assert list(pool.map(download, range(4))) == [digest] * 4
            print(
                "nginx four HTTP downloads seconds",
                round(time.monotonic() - start, 3),
                flush=True,
            )
            try:
                urlopen(base + "/_radio_bundles/" + digest)
            except HTTPError as exc:
                assert exc.code == 404
            else:
                raise AssertionError("Internal bundle location exposed")
        finally:
            nginx.terminate()
            nginx.wait()
    finally:
        gunicorn.terminate()
        gunicorn.wait()


def drill(bundle, nginx):
    import pgserver

    with tempfile.TemporaryDirectory(dir=os.environ["RADIONOVELLI_BUILD_ROOT"]) as tmp:
        work = Path(tmp)
        cluster = work / "pg"
        pg = pgserver.get_server(cluster)
        try:
            env = dict(
                os.environ,
                PGHOST=str(cluster),
                PGUSER="postgres",
                RADIO_SECRET_KEY=secrets.token_hex(32),
                RADIO_LOCAL_SQLITE="0",
                RADIO_ACCEL_BUNDLES="0",
                DJANGO_SETTINGS_MODULE="radio.settings",
                TRUST=str(work / "public"),
            )
            env["PATH"] = (
                str(Path(pgserver.__file__).parent / "pginstall/bin")
                + ":"
                + env["PATH"]
            )
            for stage in ["seed", "promoted", "restored"]:
                env.update(PGDATABASE=stage, RADIONOVELLI_BUILD_ROOT=str(work / stage))
                subprocess.run(["createdb", stage], env=env, check=True)
                if stage == "restored":
                    subprocess.run(
                        ["bash", ROOT / "staging/restore.sh", work / "backup"],
                        env=env,
                        check=True,
                    )
                subprocess.run(
                    [sys.executable, __file__, bundle, "--stage", stage],
                    env=env,
                    check=True,
                )
                if stage == "restored" and nginx:
                    verify_proxy(work, env, nginx)
                if stage == "seed":
                    subprocess.run(
                        ["bash", ROOT / "staging/backup.sh", work / "backup"],
                        env=env,
                        check=True,
                    )
        finally:
            pg.cleanup()


if __name__ == "__main__":
    parser = argparse.ArgumentParser()
    parser.add_argument("bundle", type=Path)
    parser.add_argument("--stage", choices=["seed", "promoted", "restored"])
    parser.add_argument("--nginx", type=Path)
    args = parser.parse_args()
    if args.stage:
        check(args.stage, args.bundle)
    else:
        drill(args.bundle, args.nginx)
