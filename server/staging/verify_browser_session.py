"""Exercise the LTE CDP adapter, Django session/CSRF and browser Back on loopback."""
import ast
import gzip
import hashlib
import os
from pathlib import Path
import secrets
import ssl
import subprocess
import sys
import tempfile
import threading
import time
from urllib.request import Request, urlopen
from wsgiref.simple_server import make_server, WSGIRequestHandler

ROOT = Path(__file__).resolve().parents[2]


def installed_cdp():
    archive = ROOT / "firmware/ui-prototype/lte-20261123-final/persistent-system/initramfs.cpio.gz"
    raw = gzip.decompress(archive.read_bytes())
    i = 0
    while raw[i:i + 6] == b"070701":
        h = [int(raw[i + 6 + j * 8:i + 14 + j * 8], 16) for j in range(13)]
        name = raw[i + 110:i + 109 + h[11]].decode()
        i = (i + 110 + h[11] + 3) & ~3
        if name.endswith("/cdp.py"):
            return raw[i:i + h[6]].decode()
        i = (i + h[6] + 3) & ~3
    raise ValueError("LTE CDP module missing")


def verify(work, chrome):
    os.environ.update(RADIONOVELLI_BUILD_ROOT=str(work), RADIO_SECRET_KEY=secrets.token_hex(32),
                      RADIO_LOCAL_SQLITE="1", DJANGO_SETTINGS_MODULE="radio.settings")
    sys.path.insert(0, str(ROOT / "server"))
    import django
    django.setup()
    from django.core.management import call_command
    from django.core.wsgi import get_wsgi_application
    from radio.models import Device
    from radio import views

    call_command("migrate", verbosity=0)
    token = secrets.token_hex(32)
    Device.objects.create(digest=hashlib.sha256(token.encode()).hexdigest())
    hits = []
    app = get_wsgi_application()

    def dispatch(environ, start):
        path = environ["PATH_INFO"]
        hits.append((path, bool(environ.get("HTTP_AUTHORIZATION")), bool(environ.get("HTTP_COOKIE"))))
        if path == "/fixture-player":
            start("200 OK", [("Content-Type", "text/html")])
            return [b"player"]
        return app(environ, start)

    class Quiet(WSGIRequestHandler):
        def log_message(self, *args):
            pass

    with make_server("127.0.0.1", 0, dispatch, handler_class=Quiet) as server:
        cert, key = work / "server.pem", work / "server.key"
        subprocess.run(["openssl", "req", "-x509", "-newkey", "rsa:2048", "-nodes",
                        "-days", "1", "-subj", "/CN=Radio staging",
                        "-addext", "subjectAltName=IP:127.0.0.1",
                        "-out", cert, "-keyout", key], stderr=subprocess.PIPE, check=True)
        tls = ssl.SSLContext(ssl.PROTOCOL_TLS_SERVER)
        tls.load_cert_chain(cert, key)
        server.socket = tls.wrap_socket(server.socket, server_side=True)
        server.base_environ["HTTPS"] = "on"
        home = work / "browser-home"
        os.environ["HOME"] = str(home)
        from runpy import run_path
        trust = run_path(str(ROOT / "tools/prototype-ui/browser/staging_trust.py"))
        trust["install_staging_cert"](ssl.PEM_cert_to_DER_cert(cert.read_text()))
        threading.Thread(target=server.serve_forever, daemon=True).start()
        origin = f"https://127.0.0.1:{server.server_port}"
        with urlopen(Request(origin + "/youtube/", headers={"Authorization": "Bearer " + token}),
                     context=ssl.create_default_context(cafile=cert)) as res:
            cookie = next(s.split(";", 1)[0].split("=", 1)[1] for s in res.headers.get_all("Set-Cookie") if s.startswith("sessionid="))
        scope = {"__file__": str(ROOT / "tools/prototype-ui/browser/cdp.py")}
        exec(installed_cdp(), scope)
        scope.update(_radio_origin=origin, _radio_cookie=cookie)
        source = (ROOT / "tools/prototype-ui/browser/connected_launch.c").read_text()
        literal = source.split("static const char bridge_extension[]=", 1)[1].split("static bool copy_control", 1)[0].strip().rstrip(";")
        exec("".join(ast.literal_eval(s.strip()) for s in literal.splitlines()), scope)
        views.resolve = lambda query: origin + "/fixture-player?test=1"
        try:
            with scope["Chromium"](str(chrome), str(work / "profile")) as browser:
                target = browser.call("Target.createTarget", {"url": "about:blank"})["targetId"]
                session = browser.call("Target.attachToTarget", {"targetId": target, "flatten": True})["sessionId"]

                def call(method, params=None):
                    return browser.call(method, params, session)

                def js(expr):
                    return call("Runtime.evaluate", {"expression": expr, "returnByValue": True})["result"].get("value")

                def until(expr):
                    for _ in range(100):
                        if js(expr):
                            return
                        time.sleep(.1)
                    raise AssertionError(expr)

                call("Page.enable")
                call("Network.enable")
                call("Network.setBlockedURLs", {"urls": ["*youtube.com*", "*google.com*"]})
                call("Page.navigate", {"url": "https://radio4g.invalid/youtube/"})
                until("!!document.querySelector('input[name=query]')")
                js("document.querySelector('input[name=query]').value='fixture';document.forms[0].requestSubmit()")
                until("!!document.querySelector('iframe#player')")
                js("document.querySelector('button').click()")
                until("document.querySelector('input[name=query]')?.value==='fixture'")
        finally:
            server.shutdown()
    assert hits[0][1] and all(not auth for _, auth, _ in hits[1:])
    assert any(p == "/api/v1/youtube/search" and cookie for p, _, cookie in hits)
    print("PASS bearer bootstrap, cookie/CSRF, player iframe, Back restores query")


if __name__ == "__main__":
    with tempfile.TemporaryDirectory(dir=os.environ["RADIONOVELLI_BUILD_ROOT"]) as tmp:
        verify(Path(tmp), Path(sys.argv[1]))
