"""Run the ARM client protocol probe against a disposable loopback staging server."""
import argparse
import base64
import hashlib
import json
import os
from pathlib import Path
import secrets
import shutil
import ssl
import subprocess
import sys
import tempfile
import threading
from wsgiref.simple_server import make_server, WSGIRequestHandler

ROOT = Path(__file__).resolve().parents[1]


class QuietHandler(WSGIRequestHandler):
    def log_message(self, *args):
        pass


def verify(work, probe, corpus, bundle):
    os.environ.update(
        RADIONOVELLI_BUILD_ROOT=str(work),
        RADIO_SECRET_KEY=secrets.token_hex(32),
        RADIO_LOCAL_SQLITE="1",
        DJANGO_SETTINGS_MODULE="radio.settings",
    )
    sys.path.insert(0, str(ROOT))
    import django

    django.setup()
    from cryptography.hazmat.primitives.asymmetric.ed25519 import Ed25519PrivateKey
    from django.core.management import call_command
    from django.core.wsgi import get_wsgi_application
    from radio.catalog import publish
    from radio.models import Device, Publication, Station

    call_command("migrate", verbosity=0)
    call_command("import_stations", ROOT / "staging/stations-it.json")
    # Generate a valid synthetic 1x1 RGBA PNG with no editorial rights dependency.
    import struct
    import zlib

    def chunk(kind, content):
        return struct.pack(">I", len(content)) + kind + content + struct.pack(">I", zlib.crc32(kind + content))

    png = b"\x89PNG\r\n\x1a\n" + chunk(b"IHDR", struct.pack(">IIBBBBB", 1, 1, 8, 6, 0, 0, 0))
    png += chunk(b"IDAT", zlib.compress(b"\x00\x00\xa0\x00\xff")) + chunk(b"IEND", b"")
    for label, pi, freq in [("One", "1001", 87900), ("Two", "1002", 107600)]:
        Station.objects.create(kind="fm", name=label, aliases=[" Test radio "], pi=pi, frequencies_khz=[freq], logo=png)
    publish("fm")
    publish("web")
    token = secrets.token_hex(32)
    Device.objects.create(digest=hashlib.sha256(token.encode()).hexdigest())
    key = Ed25519PrivateKey.generate()
    public = key.public_key().public_bytes_raw().hex()
    os.environ["RADIO_RELEASE_PUBLIC_KEY"] = public
    with bundle.open("rb") as f:
        digest = hashlib.file_digest(f, "sha256").hexdigest()
    meta = dict(schema=1, kind="app", model="Radio4G", version="connected-2",
                from_versions=["connected-1"], notes="Staging", bundle=dict(
                    size=bundle.stat().st_size, sha256=digest, url="/artifacts/" + digest))
    manifest, sig = work / "manifest.json", work / "manifest.sig"
    manifest.write_text(json.dumps(meta))
    sig.write_bytes(key.sign(manifest.read_bytes()))
    call_command("publish_release", bundle, manifest, sig)
    Publication.objects.filter(kind="release").update(rollout_percent=100)
    shutil.copyfile(corpus / "music.sqlite3", work / "server/music.sqlite3")
    args = ["qemu-arm", str(probe)]
    pcm, wav = work / "sample.pcm", work / "clip.wav"
    subprocess.run(["ffmpeg", "-v", "error", "-i", corpus / "clean4.wav", "-ac", "2", "-ar", "48000",
                    "-t", "12", "-f", "s16le", pcm], check=True)
    subprocess.run([*args, "--capture-fixture", pcm, wav], check=True)
    with make_server("127.0.0.1", 0, get_wsgi_application(), handler_class=QuietHandler) as server:
        cert, keyfile = work / "tls-cert.pem", work / "tls-key.pem"
        subprocess.run(["openssl", "req", "-x509", "-newkey", "rsa:2048", "-nodes",
                        "-days", "1", "-subj", "/CN=RadioNovelli offline staging",
                        "-addext", "subjectAltName=IP:127.0.0.1", "-keyout", keyfile,
                        "-out", cert], check=True, stderr=subprocess.PIPE)
        tls = ssl.SSLContext(ssl.PROTOCOL_TLS_SERVER)
        tls.load_cert_chain(cert, keyfile)
        server.socket = tls.wrap_socket(server.socket, server_side=True)
        # wsgiref builds its WSGI scheme from the CGI HTTPS variable.
        # This listener accepts only TLS, including same-origin form POSTs.
        server.base_environ["HTTPS"] = "on"
        thread = threading.Thread(target=server.serve_forever)
        thread.start()
        try:
            config = work / "config.json"
            config.touch(mode=0o600)
            config.write_text(json.dumps(dict(origin=f"https://127.0.0.1:{server.server_port}", ca_file=str(cert), environment="staging",
                                               cohort=10, release_key=public, token=token)))
            subprocess.run([*args, config, wav, "Vibe Ace", corpus / "absent_trumpet.wav"], check=True)
        finally:
            server.shutdown()
            thread.join()


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    for name in ("probe", "corpus", "bundle"):
        parser.add_argument(name, type=Path)
    args = parser.parse_args()
    with tempfile.TemporaryDirectory(dir=os.environ["RADIONOVELLI_BUILD_ROOT"]) as tmp:
        verify(Path(tmp), args.probe.resolve(), args.corpus.resolve(), args.bundle.resolve())
