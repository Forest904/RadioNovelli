"""Diagnostic export stays bounded, read-only and excludes raw credentials."""
from pathlib import Path
import subprocess
import tempfile

source=Path(__file__).resolve().parents[2]/'packaging/persistent/debug.sh'
with tempfile.TemporaryDirectory() as tmp:
    root=Path(tmp)
    for name in ('run/cellular','etc','proc/sys/kernel'):
        (root/name).mkdir(parents=True)
    (root/'proc/uptime').write_text('12.34 0\n')
    (root/'proc/sys/kernel/tainted').write_text('0\n')
    (root/'etc/radio4g-device-identity').write_text('synthetic identity\n')
    (root/'run/cellular/events.log').write_text('mono_s=12 action=pin step=pin-once result=12\n')
    (root/'run/cellular/apn').write_text('private.apn')
    log=root/'run/radio4g-ui.log'
    log.write_text('old-noise\n'*20000+'PIN=1234\nAT+CPIN="1234"\npassword=secret\n'
                   'MIC_SAVE_RESULT stage=wav-write ok=0 errno=28\nMEDIA_ERROR check=uuid errno=19\n')
    before=log.read_bytes()
    code=source.read_text()
    for prefix in ('/run/','/etc/','/proc/'): code=code.replace(prefix,str(root)+prefix)
    result=subprocess.run(['sh'],input=code,text=True,capture_output=True,check=True)
    assert 'RADIO4G_DEBUG_END' in result.stdout
    assert 'MIC_SAVE_RESULT' in result.stdout and 'MEDIA_ERROR' in result.stdout
    assert all(secret not in result.stdout for secret in ('1234','private.apn','secret','old-noise'))
    assert len(result.stdout)<2048 and log.read_bytes()==before
    print('PASS bounded filtered export; sources unchanged; no PIN/APN/password')
