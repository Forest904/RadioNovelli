"""Real host Chromium crash, failed CDP observation, cleanup and reopen."""
import argparse
import os
from pathlib import Path
import signal
import tempfile

from cdp import Chromium, ProtocolError

parser = argparse.ArgumentParser(description=__doc__)
parser.add_argument('--executable', required=True)
args = parser.parse_args()

with tempfile.TemporaryDirectory() as runtime:
    profile = Path(runtime) / 'profile'
    browser = Chromium(args.executable, profile)
    try:
        assert 'HeadlessChrome/' in browser.call('Browser.getVersion')['product']
        os.kill(browser.pid, signal.SIGKILL)
        try:
            browser.call('Browser.getVersion', timeout=2)
        except ProtocolError:
            pass
        else:
            raise AssertionError('CDP accepted a command after Chromium died')
    finally:
        browser.close()
    try:
        os.killpg(browser.pid, 0)
    except ProcessLookupError:
        pass
    else:
        raise AssertionError('Chromium process group survived cleanup')
    with Chromium(args.executable, profile) as reopened:
        assert 'HeadlessChrome/' in reopened.call('Browser.getVersion')['product']

print('PASS: real host Chromium SIGKILL, CDP failure, process cleanup and reopen')
