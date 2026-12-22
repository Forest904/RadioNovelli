"""Offline discriminant: blocked renderer versus browser pipe, real Chromium.

No network or target access. A finite JS busy loop models an unresponsive
renderer; it does not claim to reproduce the cause of the radio failure.
"""
import argparse
import tempfile
import time
from cdp import Chromium, ProtocolError

parser=argparse.ArgumentParser(description=__doc__)
parser.add_argument('--executable',required=True)
args=parser.parse_args()
with tempfile.TemporaryDirectory() as profile, Chromium(args.executable,profile) as browser:
    target=browser.call('Target.createTarget',{'url':'about:blank'})['targetId']
    session=browser.call('Target.attachToTarget',{'targetId':target,'flatten':True})['sessionId']
    # No screencast, LVGL, DNS, TLS or remote page in this first gate.
    try:
        browser.call('Runtime.evaluate',{'expression':'{const end=Date.now()+3000;while(Date.now()<end){};}'},session=session,timeout=.2)
        raise AssertionError('Expected renderer timeout')
    except ProtocolError:
        assert browser.call_phase=='reply' and browser.failure is None
    assert browser.call('Browser.getVersion',timeout=2)['product']
    time.sleep(3)
    assert browser.call('Runtime.evaluate',{'expression':'1','returnByValue':True},session=session)['result']['value']==1
    assert browser.exit_status() is None
print('PASS: renderer timeout, browser heartbeat, late reply discard and renderer recovery; no radio qualification')
