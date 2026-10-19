"""Host Chromium WebAudio -> normalized ALSA FIFO, sandbox enabled, no sound device."""
import argparse
import os
from pathlib import Path
import select
import tempfile
import time
from cdp import Chromium

parser=argparse.ArgumentParser(description=__doc__)
parser.add_argument('--executable',required=True)
args=parser.parse_args()
with tempfile.TemporaryDirectory() as directory:
    root=Path(directory)
    fifo=root/'pcm'; os.mkfifo(fifo,0o600)
    config=root/'asound.conf'
    config.write_text(Path(__file__).with_name('asound.conf').read_text().replace('/run/audio.pcm',str(fifo)))
    os.environ['RADIO_BROWSER_AUDIO']='1'; os.environ['ALSA_CONFIG_PATH']=str(config)
    # Host builds may prefer WSLg PulseAudio; the ARM build has Pulse disabled.
    os.environ['PULSE_SERVER']='unix:'+str(root/'no-pulse-server')
    fd=os.open(fifo,os.O_RDONLY|os.O_NONBLOCK)
    try:
        with Chromium(args.executable,root/'profile') as browser:
            target=browser.call('Target.createTarget',{'url':'about:blank'})['targetId']
            session=browser.call('Target.attachToTarget',{'targetId':target,'flatten':True})['sessionId']
            result=browser.call('Runtime.evaluate',{'expression':
                'window.a=new AudioContext();window.o=a.createOscillator();o.connect(a.destination);o.start();a.resume().then(()=>a.state)',
                'userGesture':True,'awaitPromise':True,'returnByValue':True},session=session)
            assert result.get('result',{}).get('value')=='running',result
            start=time.monotonic(); total=nonzero=0
            while time.monotonic()-start<3:
                if select.select([fd],[],[],.05)[0]:
                    # Model the radio's clocked receiver, never an unbounded
                    # drain of the ALSA null slave (which has no hardware clock).
                    data=os.read(fd,3840); total+=len(data); nonzero+=sum(x!=0 for x in data)
                    time.sleep(.02)
            assert total>48000*4 and nonzero>1000,(total,nonzero)
            assert total<48000*4*6,('Unpaced audio',total)
            browser.call('Runtime.evaluate',{'expression':'o.stop();a.close()'},session=session)
            print('PASS sandboxed Chromium ALSA FIFO: bytes=%d nonzero=%d elapsed_ms=%d hardware_access=none' %
                  (total,nonzero,1000*(time.monotonic()-start)))
    finally:
        os.close(fd)
