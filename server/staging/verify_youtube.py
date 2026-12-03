"""Exercise the native YouTube path and verify an OTA against local HTTPS."""
import argparse
import base64
import hashlib
import io
import json
import os
from pathlib import Path
import secrets
import shlex
import ssl
import subprocess
import sys
import tempfile
import threading
import time
from unittest.mock import patch
from urllib.parse import parse_qs, urlencode, urlsplit
from urllib.request import urlopen
from wsgiref.simple_server import make_server

from verify_connected_client import QuietHandler

SERVER = Path(__file__).resolve().parents[1]
BROWSER = SERVER.parent / "tools/prototype-ui/browser"
sys.path.insert(0, str(SERVER))
sys.path.insert(0, str(BROWSER))
from test_youtube_feed import FAKE_API, FAKE_IFRAME

VIDEO_ID = "abcdefghijk"


def upstream(url, *, timeout):
    endpoint = urlsplit(url)
    assert endpoint.hostname == "www.googleapis.com" and endpoint.path == "/youtube/v3/search"
    query = parse_qs(endpoint.query)
    assert query["videoEmbeddable"] == ["true"] and timeout == 4
    items = [] if query["q"] == ["empty"] else [{"id": {"videoId": VIDEO_ID}}]
    return io.BytesIO(json.dumps({"items": items}).encode())


def browser_executable(work, chromium, cert):
    public = subprocess.check_output(["openssl", "x509", "-in", str(cert), "-pubkey", "-noout"])
    der = subprocess.check_output(["openssl", "pkey", "-pubin", "-outform", "DER"], input=public)
    pin = base64.b64encode(hashlib.sha256(der).digest()).decode()
    wrapper = work / "chromium"
    wrapper.write_text("#!/bin/sh\nexec " + shlex.join([
        str(chromium), "--ignore-certificate-errors-spki-list=" + pin
    ]) + ' "$@"\n')
    wrapper.chmod(0o700)
    return wrapper


def verify_ota(bundle, work, origin, ca):
    from cryptography.hazmat.primitives.asymmetric.ed25519 import Ed25519PrivateKey
    from django.core.management import call_command
    from django.core.management.base import CommandError
    from radio.models import Publication

    signer = Ed25519PrivateKey.generate()
    os.environ["RADIO_RELEASE_PUBLIC_KEY"] = signer.public_key().public_bytes_raw().hex()
    data = bundle.read_bytes()
    digest = hashlib.sha256(data).hexdigest()
    descriptor = {"size": len(data), "sha256": digest, "url": "/artifacts/" + digest}
    meta = {"schema": 1, "kind": "app", "model": "Radio4G", "version": "connected-14",
            "from_versions": ["connected-13"], "notes": "Collaudo locale", "bundle": descriptor}
    manifest, signature = work / "manifest.json", work / "manifest.sig"
    manifest.write_text(json.dumps(meta))
    signature.write_bytes(signer.sign(manifest.read_bytes()))
    tampered = work / "tampered"
    tampered.write_bytes(data + b"\0")
    try:
        call_command("publish_release", tampered, manifest, signature, verbosity=0)
    except CommandError as exc:
        assert str(exc) == "Bundle diverso dal manifesto firmato"
    else:
        raise AssertionError("Tampered OTA bundle accepted")
    call_command("publish_release", bundle, manifest, signature, verbosity=0)

    def get(path):
        with urlopen(origin + path, context=ca, timeout=5) as response:
            return response.read()

    def sync(version, cohort):
        query = urlencode(dict(model="Radio4G", app=version, cohort=cohort, schema=1))
        return json.loads(get("/api/v1/sync?" + query))

    assert not sync("connected-13", 0).get("release")
    assert Publication.objects.filter(kind="release", version="connected-14").update(rollout_percent=1) == 1
    offer = sync("connected-13", 0)["release"]
    assert offer["version"] == "connected-14"
    envelope_data = get(offer["url"])
    assert hashlib.sha256(envelope_data).hexdigest() == offer["sha256"]
    envelope = json.loads(envelope_data)
    payload = base64.b64decode(envelope["payload"], validate=True)
    signer.public_key().verify(base64.b64decode(envelope["signature"], validate=True), payload)
    assert json.loads(payload)["bundle"] == descriptor
    received = get(descriptor["url"])
    assert received == data and hashlib.sha256(received).hexdigest() == digest
    assert not sync("connected-12", 0).get("release")
    assert not sync("connected-13", 1).get("release")
    print("OTA_HTTPS PASS firma, download, hash, compatibilità e coorte")


def run(work, args):
    os.environ.update(RADIONOVELLI_BUILD_ROOT=str(work), RADIO_SECRET_KEY=secrets.token_hex(32),
                      RADIO_YOUTUBE_SEARCHES_PER_UTC_DAY="3", YOUTUBE_API_KEY="fixture",
                      DJANGO_SETTINGS_MODULE="radio.settings")
    import django
    django.setup()
    from django.core.management import call_command
    from django.core.wsgi import get_wsgi_application
    from radio import views
    from radio.models import Device

    call_command("migrate", verbosity=0)
    token = secrets.token_hex(32)
    Device.objects.create(digest=hashlib.sha256(token.encode()).hexdigest())
    cert, key = work / "tls.pem", work / "tls.key"
    subprocess.run(["openssl", "req", "-x509", "-newkey", "rsa:2048", "-nodes", "-days", "1",
                    "-subj", "/CN=Radio4G offline", "-addext", "subjectAltName=IP:127.0.0.1",
                    "-keyout", str(key), "-out", str(cert)], check=True, stderr=subprocess.PIPE)

    render = views.render
    django_app = get_wsgi_application()
    player_requests = 0

    def render_fixture(request, template, *a, **kw):
        nonlocal player_requests
        response = render(request, template, *a, **kw)
        if template == "youtube_player.html":
            player_requests += 1
            if player_requests == 1:
                time.sleep(2.4)
            response.content = response.content.replace(b"https://www.youtube.com", origin.encode())
        return response

    def app(environ, start_response):
        path = environ["PATH_INFO"]
        if path in ("/iframe_api", "/embed/" + VIDEO_ID):
            body, content_type = ((FAKE_API, "text/javascript") if path == "/iframe_api"
                                  else (FAKE_IFRAME, "text/html"))
            start_response("200 OK", [("Content-Type", content_type)])
            return [body]
        return django_app(environ, start_response)

    with make_server("127.0.0.1", 0, app, handler_class=QuietHandler) as server:
        origin = f"https://127.0.0.1:{server.server_port}"
        tls = ssl.SSLContext(ssl.PROTOCOL_TLS_SERVER)
        tls.load_cert_chain(cert, key)
        server.socket = tls.wrap_socket(server.socket, server_side=True)
        server.base_environ["HTTPS"] = "on"
        config = work / "connected.json"
        config.touch(mode=0o600)
        config.write_text(json.dumps(dict(origin=origin, ca_file=str(cert), environment="staging",
                                          cohort=0, release_key="0" * 64, token=token)))
        with patch.object(views, "urlopen", upstream), patch.object(views, "render", render_fixture):
            thread = threading.Thread(target=server.serve_forever)
            thread.start()
            try:
                log = subprocess.run([str(args.simulator), "--youtube-test"], check=True,
                                     stdout=subprocess.PIPE, stderr=subprocess.STDOUT, text=True,
                                     timeout=60, env=dict(os.environ, SDL_VIDEODRIVER="dummy",
                                         RADIO_BROWSER_EXECUTABLE=str(browser_executable(work, args.chromium, cert)),
                                         RADIO_BROWSER_RUNTIME=str(work / "runtime"),
                                         RADIO_BROWSER_TEST_DIAGNOSTICS="1",
                                         RADIO_YOUTUBE_CAPTURE="854x480",
                                         RADIO_YOUTUBE_TEST_CONFIG=str(config),
                                         RADIO_YOUTUBE_TEST_PAGE=origin + "/youtube/player/"))
                print(log.stdout)
                assert "BROWSER_YOUTUBE_NAVIGATION_PENDING" in log.stdout
                assert "YOUTUBE_UI PASS" in log.stdout
                subprocess.run([args.qemu, "-cpu", "cortex-a9", str(args.arm_probe),
                                "--youtube-fixture", str(config), VIDEO_ID], check=True, timeout=15)
                if args.bundle:
                    verify_ota(args.bundle, work, origin, ssl.create_default_context(cafile=str(cert)))
            except subprocess.CalledProcessError as exc:
                if isinstance(exc.stdout, str):
                    print(exc.stdout)
                raise
            finally:
                server.shutdown()
                thread.join()


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    for name in ("chromium", "simulator", "arm_probe"):
        parser.add_argument(name, type=lambda path: Path(path).resolve())
    parser.add_argument("--qemu", default="qemu-arm")
    parser.add_argument("--bundle", type=lambda path: Path(path).resolve())
    options = parser.parse_args()
    with tempfile.TemporaryDirectory(dir=os.environ["RADIONOVELLI_BUILD_ROOT"]) as temp:
        run(Path(temp), options)
