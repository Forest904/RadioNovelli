"""Execute service startup through runtime readiness, including packaged scripts.

Hardware prerequisites and the UI after startup are fixture boundaries. The
actual safe(), verify(), API check and runtime invocation execute as shell.
"""
import hashlib
import os
from pathlib import Path
import subprocess
import sys
import tempfile


def check(source):
    code = source.read_text()
    # Stop immediately before Camera/UI startup, after the Browser contract.
    prefix = code.split('    if [ -x /usr/bin/radio4g-camera-service ]; then\n', 1)[0]
    assert prefix != code
    with tempfile.TemporaryDirectory() as directory:
        root = Path(directory)
        (root/'current').mkdir()
        app = root/'current/radio4g-ui'
        app.write_text('#!/bin/sh\necho "${TEST_API:-radio4g-browser-v2}"\n')
        app.chmod(0o755)
        (root/'current/SHA256SUMS').write_text(hashlib.sha256(app.read_bytes()).hexdigest()+'  radio4g-ui\n')
        for name, body in {
            'radio4g-browser-launch': '[ "$1" = --idle ] || exit 2\necho idle >> "$EVENTS"\nexit "${BUSY:-0}"',
            'radio4g-browser-runtime': '[ "$1" = start ] || exit 2\necho runtime-start >> "$EVENTS"\nexit "${RUNTIME_FAIL:-0}"',
            'mount': 'echo "/dev/mmcblk2p10 on /persist type ext4 (ro,relatime)"',
            'pidof': '[ "$1" = boardctl ] && echo 123',
        }.items():
            path = root/name
            path.write_text('#!/bin/sh\n'+body+'\n')
            path.chmod(0o755)
        (root/'tainted').write_text('0\n')
        (root/'gpio').write_text('ram-amp_unmute out lo\nram-amp_fault out hi\nram-amp_power out lo\nram-dab_power out lo\n')
        prefix = prefix.replace('root=/persist/app', 'root='+str(root))
        for path in ('/run/radio4g-app-root','/run/cellular/owned'):
            prefix = prefix.replace(path,str(root/'absent'))
        prefix = prefix.replace('/proc/sys/kernel/tainted',str(root/'tainted'))
        prefix = prefix.replace('/sys/kernel/debug/gpio',str(root/'gpio'))
        prefix = prefix.replace('/usr/bin/radio4g-browser-',str(root/'radio4g-browser-'))
        prefix = prefix.replace('/run/radio4g-browser-runtime.log',str(root/'runtime.log'))
        prefix = prefix.replace('/run/radio4g-',str(root/'radio4g-'))
        prefix = prefix.replace('7</persist','7<'+str(root))
        script = root/'service'
        script.write_text(prefix+'    echo LOCAL_START\n    ;;\n*) exit 2;;\nesac\n')
        for fault, values in [('ok',{}),('mount',{'RUNTIME_FAIL':'1'}),
                              ('busy',{'BUSY':'1'}),('api',{'TEST_API':'radio4g-browser-v1'})]:
            events = root/'events'
            events.write_text('')
            result = subprocess.run(['sh',str(script),'start'],capture_output=True,text=True,
                env=dict(os.environ,PATH=str(root)+':'+os.environ['PATH'],EVENTS=str(events),**values))
            assert (result.returncode==0)==(fault in ('ok','mount')), (fault,result)
            assert events.read_text().splitlines()==(['idle','runtime-start'] if fault in ('ok','mount') else ['idle']), (fault,events.read_text())
            if fault in ('ok','mount'):
                assert 'LOCAL_START' in result.stdout
                assert 'BROWSER_RUNTIME_START confirmed='+('1' if fault=='ok' else '0') in result.stdout
    print('PASS Browser service: idle/API/start, optional failure; '+str(source))


if __name__ == '__main__':
    check(Path(sys.argv[1]) if len(sys.argv)>1 else Path(__file__).resolve().parents[2]/'packaging/persistent/app.sh')
