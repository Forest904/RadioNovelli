"""Real PC Chromium certificate checks; no certificate-validation bypass."""
import argparse
import http.server
from pathlib import Path
import ssl
import subprocess
import tempfile
import threading
from cdp import Chromium

parser = argparse.ArgumentParser(description=__doc__)
parser.add_argument('--executable', required=True)
parser.add_argument('--online', action='store_true', help='Also validate a public HTTPS certificate on the PC')
args = parser.parse_args()


class Handler(http.server.BaseHTTPRequestHandler):
    def do_GET(self):
        self.send_response(200)
        self.end_headers()
        self.wfile.write(b'certificate fixture')

    def log_message(self, *args):
        pass


with tempfile.TemporaryDirectory() as directory:
    path = Path(directory)
    subprocess.run(['openssl', 'req', '-x509', '-newkey', 'rsa:2048', '-nodes',
                    '-keyout', str(path / 'key.pem'), '-out', str(path / 'cert.pem'),
                    '-days', '1', '-subj', '/CN=localhost', '-addext', 'subjectAltName=DNS:localhost'],
                   check=True, stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
    server = http.server.ThreadingHTTPServer(('127.0.0.1', 0), Handler)
    context = ssl.SSLContext(ssl.PROTOCOL_TLS_SERVER)
    context.load_cert_chain(path / 'cert.pem', path / 'key.pem')
    server.socket = context.wrap_socket(server.socket, server_side=True)
    threading.Thread(target=server.serve_forever, daemon=True).start()
    try:
        with Chromium(args.executable, path / 'profile') as browser:
            target = browser.call('Target.createTarget', {'url': 'about:blank'})['targetId']
            session = browser.call('Target.attachToTarget', {'targetId': target, 'flatten': True})['sessionId']
            result = browser.call('Page.navigate', {'url': f'https://localhost:{server.server_port}/'}, session=session)
            assert result.get('errorText') == 'net::ERR_CERT_AUTHORITY_INVALID', result
            print('PASS: self-signed HTTPS rejected by Chromium')
            if args.online:
                result = browser.call('Page.navigate', {'url': 'https://example.com/'}, session=session, timeout=30)
                assert not result.get('errorText'), result
                print('PASS: public HTTPS accepted with default certificate verification')
    finally:
        server.shutdown()
        server.server_close()
