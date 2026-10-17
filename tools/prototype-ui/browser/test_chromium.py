"""Real host Chromium pipe/input/render smoke test. Not ARM qualification."""
import argparse
import base64
import http.server
from pathlib import Path
import tempfile
import threading
import time
from cdp import Chromium

parser = argparse.ArgumentParser(description=__doc__)
parser.add_argument('--executable', required=True)
parser.add_argument('--output', type=Path, required=True)
args = parser.parse_args()
args.output.mkdir(parents=True, exist_ok=True)


class Handler(http.server.BaseHTTPRequestHandler):
    def do_GET(self):
        body = b'<!doctype html><meta charset="utf-8"><style>body{font:24px sans-serif}input{font:24px sans-serif;width:600px;height:60px}</style><h1>Radio4G browser fixture</h1><input id="entry" autofocus><p>Touch, testo e ritorno indipendenti dalla rete esterna.</p>'
        self.send_response(200)
        self.send_header('Content-Type', 'text/html; charset=utf-8')
        self.send_header('Content-Length', str(len(body)))
        self.end_headers()
        self.wfile.write(body)

    def log_message(self, *args):
        pass


server = http.server.ThreadingHTTPServer(('127.0.0.1', 0), Handler)
threading.Thread(target=server.serve_forever, daemon=True).start()
try:
    for iteration in range(2):
        with tempfile.TemporaryDirectory(dir=args.output) as profile, Chromium(args.executable, profile) as browser:
            print(browser.call('Browser.getVersion'), flush=True)
            target = browser.call('Target.createTarget', {'url': 'about:blank'})['targetId']
            session = browser.call('Target.attachToTarget', {'targetId': target, 'flatten': True})['sessionId']
            def call(method, params=None):
                return browser.call(method, params, session=session)
            call('Page.enable')
            call('Emulation.setDeviceMetricsOverride', {'width': 1024, 'height': 480, 'deviceScaleFactor': 1, 'mobile': False})
            call('Page.navigate', {'url': f'http://127.0.0.1:{server.server_port}/'})
            for _ in range(50):
                ready = call('Runtime.evaluate', {'expression': '!!document.getElementById("entry")', 'returnByValue': True})
                if ready['result'].get('value'):
                    break
                time.sleep(.1)
            else:
                raise RuntimeError('Local page did not load')
            call('Runtime.evaluate', {'expression': 'document.getElementById("entry").blur()'})
            rectangle = call('Runtime.evaluate', {'expression':
                'JSON.stringify(document.getElementById("entry").getBoundingClientRect().toJSON())',
                'returnByValue': True})['result']['value']
            import json
            rectangle = json.loads(rectangle)
            call('Emulation.setTouchEmulationEnabled', {'enabled': True, 'maxTouchPoints': 1})
            call('Input.dispatchTouchEvent', {'type': 'touchStart', 'touchPoints':
                [{'x': rectangle['x'] + 30, 'y': rectangle['y'] + 30}]})
            call('Input.dispatchTouchEvent', {'type': 'touchEnd', 'touchPoints': []})
            call('Input.insertText', {'text': 'caffè Radio4G'})
            result = call('Runtime.evaluate', {'expression': 'document.getElementById("entry").value', 'returnByValue': True})
            assert result['result']['value'] == 'caffè Radio4G', result
            data = base64.b64decode(call('Page.captureScreenshot', {'format': 'png'})['data'])
            (args.output / f'frame-{iteration}.png').write_bytes(data)
            call('Network.enable')
            call('Network.emulateNetworkConditions', {'offline': True, 'latency': 0,
                 'downloadThroughput': 0, 'uploadThroughput': 0})
            result = call('Page.navigate', {'url': f'http://127.0.0.1:{server.server_port}/offline'})
            assert result.get('errorText') == 'net::ERR_INTERNET_DISCONNECTED', result
            call('Network.emulateNetworkConditions', {'offline': False, 'latency': 0,
                 'downloadThroughput': -1, 'uploadThroughput': -1})
            result = call('Page.navigate', {'url': f'http://127.0.0.1:{server.server_port}/restored'})
            assert not result.get('errorText'), result
    print('PASS: host Chromium, two sessions, touch/UTF-8 input, PNG rendering, offline/restore and cleanup')
finally:
    server.shutdown()
    server.server_close()
