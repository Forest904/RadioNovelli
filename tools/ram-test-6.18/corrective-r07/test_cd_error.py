#!/usr/bin/env python3
"""Add drive-status EIO to the canonical CD harness without altering gate outputs."""
from pathlib import Path
import shlex
import subprocess
import sys
import tempfile

build=Path(sys.argv[1]).resolve()
app=Path(__file__).resolve().parents[2]/'prototype-ui'
source=app/'tests/cd_audio_test.c'
text=source.read_text().replace('static bool disc_present;', 'static bool disc_present; static atomic_bool drive_error;')
text=text.replace('if(request==CDROM_DRIVE_STATUS) { va_end(args);',
    'if(request==CDROM_DRIVE_STATUS) { va_end(args); if(atomic_load(&drive_error)) { errno=EIO; return -1; }')
anchor='    send_command(&cd,CD_CMD_EJECT);'
assert text.count(anchor)==1
text=text.replace(anchor,'''    atomic_store(&drive_error,true);
    send_command(&cd,CD_CMD_REFRESH);
    wait_state(&cd,CD_ERROR);
    usleep(50000);
    assert(!pins[BOARD_DVD_POWER]);
    atomic_store(&drive_error,false);
    send_command(&cd,CD_CMD_EJECT);''')
text=text.replace('atomic_load(&ejects)==1 && atomic_load(&drive_opens)==before);',
                  'atomic_load(&ejects)==1 && atomic_load(&drive_opens)==before+1);')
commands=subprocess.check_output(['ninja','-t','commands','cd-audio-test'],cwd=build,text=True).splitlines()
compile_line=next(c for c in commands if 'tests/cd_audio_test.c.o' in c and ' -c ' in c)
link_line=commands[-1].split('&&')[1].strip()
with tempfile.TemporaryDirectory(prefix='r07-cd-error-') as directory:
    root=Path(directory)
    test=root/'test.c'; test.write_text(text)
    obj=root/'test.o'; exe=root/'test'
    command=shlex.split(compile_line)
    old_obj=command[command.index('-o')+1]
    command[command.index('-o')+1]=str(obj)
    command[command.index('-c')+1]=str(test)
    if '-MF' in command: command[command.index('-MF')+1]=str(root/'test.d')
    subprocess.run(command,cwd=build,check=True)
    command=shlex.split(link_line)
    command[command.index(old_obj)]=str(obj)
    command[command.index('-o')+1]=str(exe)
    subprocess.run(command,cwd=build,check=True)
    subprocess.run(['python3',str(app/'r06/audio_transport_test.py'),str(exe)],check=True)
