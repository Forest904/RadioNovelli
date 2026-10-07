"""Exercise the real shell harness against isolated fake proc/GPIO/commands."""
import os
from pathlib import Path
import subprocess
import tempfile

source = Path(__file__).with_name('dab-test.sh').read_text()
for case in ('inspect', 'mounted', 'ui-active', 'gpio-failure', 'zero', 'no-reference'):
    with tempfile.TemporaryDirectory() as directory:
        root = Path(directory)
        (root / 'run').mkdir(); (root / 'proc').mkdir(); (root / 'bin').mkdir()
        os.mkfifo(root / 'run/board.fifo')
        (root / 'gpio').write_text('')
        (root / 'tainted').write_text('0\n')
        (root / 'mounts').write_text('/dev/mmcblk2p10 /persist ext4 ro 0 0\n' if case == 'mounted' else '')
        script = source.replace('/sys/kernel/debug/gpio', str(root / 'gpio'))
        script = script.replace('/proc/sys/kernel/tainted', str(root / 'tainted'))
        script = script.replace('/proc/mounts', str(root / 'mounts'))
        script = script.replace('/proc/[0-9]', str(root / 'proc/[0-9]'))
        script = script.replace('/run/', str(root / 'run') + '/')
        (root / 'test.sh').write_text(script)
        stubs = {
            'id': '#!/bin/sh\necho 0\n',
            'sleep': '#!/bin/sh\nexit 0\n',
            'pidof': '#!/bin/sh\n[ "$1" = boardctl ] && { echo 123; exit 0; }\n[ "$CASE" = ui-active ] && { echo 456; exit 0; }\nexit 1\n',
            'dab-diagnostic': '#!/bin/sh\necho diagnostic >> "$TEST_ROOT/commands"\n[ "$CASE" = zero ] && exit 10\nexit 0\n',
            'dab-fifo': '''#!/usr/bin/python3
import os,sys
from pathlib import Path
r=Path(os.environ['TEST_ROOT']); name,value=sys.argv[-2:]
with (r/'commands').open('a') as f: f.write(name+' '+value+'\\n')
if os.environ['CASE']=='gpio-failure' and name=='dab_power': sys.exit(1)
values={}
for line in (r/'gpio').read_text().splitlines():
 fields=line.split(); values[fields[0]]=fields[2]
values['ram-'+name]='hi' if value=='1' else 'lo'
(r/'gpio').write_text(''.join(k+' out '+v+'\\n' for k,v in values.items()))
''',
        }
        for name, content in stubs.items():
            p = root / 'bin' / name; p.write_text(content); p.chmod(0o755)
        args = ['--scan', '16', '18', '--accept-db-rebuild'] if case in ('zero', 'no-reference') else ['--inspect']
        env = dict(os.environ, PATH=str(root / 'bin') + ':' + os.environ['PATH'],
                   TEST_ROOT=str(root), CASE=case, DAB_RF_REFERENCE='' if case == 'no-reference' else 'test fixture')
        result = subprocess.run(['sh', str(root / 'test.sh'), *args], env=env,
                                capture_output=True, text=True, timeout=10)
        expected = {'inspect': 0, 'mounted': 3, 'ui-active': 3, 'gpio-failure': 20,
                    'zero': 10, 'no-reference': 2}[case]
        assert result.returncode == expected, (case, result.returncode, result.stdout, result.stderr)
        if case in ('mounted', 'ui-active', 'no-reference'):
            assert not (root / 'commands').exists(), case
        elif case == 'gpio-failure':
            assert 'gpio_safe=unconfirmed' in result.stdout
            assert 'diagnostic' not in (root / 'commands').read_text()
        else:
            assert 'gpio_safe=1' in result.stdout and not (root / 'run/dab-test.lock').exists()
            state = (root / 'gpio').read_text()
            assert 'ram-dab_power out lo' in state and 'ram-amp_power out lo' in state
        print(f'PASS harness {case}: exit={result.returncode}')
