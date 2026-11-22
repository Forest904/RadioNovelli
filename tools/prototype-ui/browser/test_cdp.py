"""Host process/pipe failure tests, no radio or external network."""
import os
import contextlib
import io
from pathlib import Path
import tempfile
import time
import unittest
from unittest.mock import patch
from cdp import Chromium, ProtocolError

FAKE = '''#!/usr/bin/python3
import os,json,time
buffer=bytearray()
while True:
 data=os.read(3,4096)
 if not data: break
 buffer.extend(data)
 while 0 in buffer:
  end=buffer.index(0); m=json.loads(buffer[:end]); del buffer[:end+1]
  if m['method']=='crash': os._exit(19)
  if m['method']=='hang': time.sleep(10)
  if m['method']=='event_flood':
   for i in range(140):
    os.write(4,json.dumps({'method':'Page.frameNavigated','params':{'url':'secret'}}).encode()+b'\\0')
  if m['method']=='network_flood':
   for i in range(300):
    os.write(4,json.dumps({'method':'Network.requestWillBeSent',
      'params':{'url':'https://secret.invalid/token'}}).encode()+b'\\0')
   os.write(4,json.dumps({'method':'Media.playerPropertiesChanged','params':{'properties':[
    {'name':'kVideoDecoderName','value':'V4L2VideoDecoder secret-token'},
    {'name':'kIsPlatformVideoDecoder','value':'true'},
    {'name':'kIsPlatformVideoDecoder','value':'secret'}]}}).encode()+b'\\0')
  if m['method']=='frames':
   for i in range(3):
    os.write(4,json.dumps({'method':'Page.screencastFrame','sessionId':'test',
      'params':{'sessionId':i,'data':'synthetic-'+str(i)}}).encode()+b'\\0')
  if m['method']=='error': r={'id':m['id'],'error':{'message':'fixture failure'}}
  else: r={'id':m['id'],'result':{'echo':m['params']}}
  raw=json.dumps(r).encode()+b'\\0'
  os.write(4,raw[:3]); os.write(4,raw[3:])
'''


@unittest.skipIf(os.geteuid() == 0, 'Run as an unprivileged host user')
class PipeTest(unittest.TestCase):
    def setUp(self):
        self.temp = tempfile.TemporaryDirectory()
        self.exe = Path(self.temp.name) / 'fake-chromium'
        self.exe.write_text(FAKE)
        self.exe.chmod(0o700)

    def tearDown(self):
        self.temp.cleanup()

    def test_reopen_and_unicode(self):
        for _ in range(3):
            with Chromium(self.exe, self.temp.name) as browser:
                self.assertEqual(browser.call('echo', {'text': 'caffè "\\'}), {'echo': {'text': 'caffè "\\'}})
            with self.assertRaises(ChildProcessError):
                os.waitpid(browser.pid, os.WNOHANG)

    def test_errors_and_crash(self):
        with Chromium(self.exe, self.temp.name) as browser:
            with self.assertRaisesRegex(ProtocolError, 'fixture failure'):
                browser.call('error')
            with self.assertRaises(ProtocolError):
                browser.call('crash')
            deadline = time.monotonic() + 2
            while browser.exit_status() is None and time.monotonic() < deadline:
                time.sleep(.01)
            self.assertEqual(browser.exit_status(), {'code': os.CLD_EXITED, 'status': 19})
            self.assertEqual(browser.exit_status(), {'code': os.CLD_EXITED, 'status': 19})

    def test_timeout_cleanup(self):
        started = time.monotonic()
        with Chromium(self.exe, self.temp.name) as browser:
            with self.assertRaises(ProtocolError):
                browser.call('hang', timeout=.1)
            self.assertIsNone(browser.exit_status())
        self.assertLess(time.monotonic() - started, 3)
        browser.close()

    def test_screencast_coalesces_without_losing_ack(self):
        with Chromium(self.exe, self.temp.name) as browser:
            browser.call('frames')
            frame, acknowledgements = browser.take_frame()
            self.assertEqual(frame['params']['data'], 'synthetic-2')
            self.assertEqual(acknowledgements, [('test', 0), ('test', 1), ('test', 2)])
            self.assertEqual(browser.take_frame(), (None, []))
            self.assertTrue(browser.events.empty())

    def test_unsafe_arguments(self):
        for arg in ['--no-sandbox', '--ignore-certificate-errors', '--remote-debugging-port=9222']:
            with self.assertRaises(ProtocolError):
                Chromium(self.exe, self.temp.name, [arg])

    def test_unsubscribed_event_burst_leaves_transport_responsive(self):
        with Chromium(self.exe, self.temp.name, event_methods={'Inspector.targetCrashed'}) as browser:
            browser.call('event_flood')
            self.assertTrue(browser.events.empty())
            self.assertEqual(browser.call('echo', {'ok': True}), {'echo': {'ok': True}})

    def test_control_flood_reports_cause_without_chromium_crash(self):
        with Chromium(self.exe, self.temp.name) as browser:
            with self.assertRaises(ProtocolError):
                browser.call('event_flood')
            self.assertEqual(browser.failure_kind, 'event_queue_full')
            self.assertIsNone(browser.exit_status())
            self.assertEqual(browser.events.qsize(), 128)

    def test_media_network_flood_is_bounded_and_private(self):
        output = io.StringIO()
        with patch.dict(os.environ, {'RADIO_BROWSER_TEST_DIAGNOSTICS': '1'}), contextlib.redirect_stderr(output):
            with Chromium(self.exe, self.temp.name) as browser:
                browser.call('network_flood')
                self.assertTrue(browser.events.empty())
                self.assertIsNone(browser.failure)
        self.assertIn('BROWSER_DECODER V4L2VideoDecoder', output.getvalue())
        self.assertIn('BROWSER_DECODER platform=true', output.getvalue())
        self.assertNotIn('secret', output.getvalue())

    def test_diagnostics_do_not_log_payloads(self):
        output = io.StringIO()
        with patch.dict(os.environ, {'RADIO_BROWSER_TEST_DIAGNOSTICS': '1'}), contextlib.redirect_stderr(output):
            with Chromium(self.exe, self.temp.name) as browser:
                browser.call('Page.navigate', {'url': 'https://private.invalid/secret'})
                browser.call('private-method-secret', {'password': 'credential-secret'})
                with self.assertRaises(ProtocolError):
                    browser.call('hang', timeout=.05)
        log = output.getvalue()
        self.assertNotIn('secret', log)
        self.assertNotIn('private.invalid', log)
        self.assertIn('method=Page.navigate', log)
        self.assertIn('outcome=timeout', log)
        self.assertIn('BROWSER_EXIT_BEFORE_CLEANUP', log)


if __name__ == '__main__':
    unittest.main()
