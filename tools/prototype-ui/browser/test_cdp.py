"""Host process/pipe failure tests, no radio or external network."""
import os
from pathlib import Path
import tempfile
import time
import unittest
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

    def test_timeout_cleanup(self):
        started = time.monotonic()
        with Chromium(self.exe, self.temp.name) as browser:
            with self.assertRaises(ProtocolError):
                browser.call('hang', timeout=.1)
        self.assertLess(time.monotonic() - started, 3)
        browser.close()

    def test_unsafe_arguments(self):
        for arg in ['--no-sandbox', '--ignore-certificate-errors', '--remote-debugging-port=9222']:
            with self.assertRaises(ProtocolError):
                Chromium(self.exe, self.temp.name, [arg])


if __name__ == '__main__':
    unittest.main()
