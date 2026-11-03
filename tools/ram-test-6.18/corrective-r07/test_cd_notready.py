#!/usr/bin/env python3
"""Discriminating regression: current fixture rejects the 30 October worker."""
from pathlib import Path
import resource
import shlex
import subprocess
import sys
import tempfile

build=Path(sys.argv[1]).resolve()
root=Path(__file__).resolve().parents[3]
commands=subprocess.check_output(['ninja','-t','commands','cd-audio-test'],cwd=build,text=True).splitlines()
link=shlex.split(commands[-1].split('&&')[1].strip())
with tempfile.TemporaryDirectory(prefix='r07-cd-notready-') as directory:
    temp=Path(directory)
    old=temp/'cd_audio.c'
    old.write_bytes(subprocess.check_output(['git','show','1631b2b:tools/prototype-ui/platform/cd_audio.c'],cwd=root))
    line=next(c for c in commands if 'platform/cd_audio.c.o' in c and ' -c ' in c)
    command=shlex.split(line)
    obj=command[command.index('-o')+1]
    command[command.index('-o')+1]=str(temp/'old.o')
    command[command.index('-c')+1]=str(old)
    if '-MF' in command: command[command.index('-MF')+1]=str(temp/'old.d')
    subprocess.run(command,cwd=build,check=True)
    link[link.index(obj)]=str(temp/'old.o')
    link[link.index('-o')+1]=str(temp/'old-test')
    subprocess.run(link,cwd=build,check=True)
    resource.setrlimit(resource.RLIMIT_CORE,(0,0))
    result=subprocess.run([str(temp/'old-test'),'http://127.0.0.1/unused'],capture_output=True,text=True,timeout=20)
    assert result.returncode!=0,result.stdout+result.stderr
    assert 'CD_TOC_FAILED phase=drive_status status=3' in result.stderr,result.stderr
    assert 'cd_audio_snapshot(&cd).state==CD_WAITING' in result.stderr,result.stderr
    print('EXPECTED_FAIL: 30 October worker powers off after not-ready deadline; current host fixture requires retained power/fd')
