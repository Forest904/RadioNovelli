#!/usr/bin/env python3
"""Exercise the new snapshot in the existing 1024x600 simulator fixture."""
import os
from pathlib import Path
import shlex
import subprocess
import sys
import tempfile

build=Path(sys.argv[1]).resolve()
output=Path(sys.argv[2]).resolve()
assert not output.exists()
output.mkdir(parents=True)
app=Path(__file__).resolve().parents[2]/'prototype-ui'
source=(app/'platform/simulator.c').read_text()
anchor='    if(!labels_fit(s->view.screen) || !capture(s,directory,"u16-cd-toc")) return 2;'
assert source.count(anchor)==1
source=source.replace(anchor,'''
    cd_snapshot_t saved=fixture.snapshot;
    fixture.snapshot=(cd_snapshot_t){.state=CD_WAITING,.safe=true,.revision=saved.revision+1};
    pump(s,100);
    if(s->mock.starts || !labels_fit(s->view.screen) || !capture(s,directory,"cd-waiting")) return 2;
    unsigned wait_commands=fixture.commands;
    click(s,882,235); /* Explicit Eject remains available while waiting. */
    if(fixture.commands!=wait_commands+1 || fixture.last!=CD_CMD_EJECT) return 2;
    fixture.snapshot=saved; fixture.snapshot.revision+=3; pump(s,100);
'''+anchor)
commands=subprocess.check_output(['ninja','-t','commands','radio4g-sim'],cwd=build,text=True).splitlines()
line=next(c for c in commands if 'platform/simulator.c.o' in c and ' -c ' in c)
with tempfile.TemporaryDirectory(prefix='r07-wait-ui-') as directory:
    temp=Path(directory)
    test=temp/'simulator.c'; test.write_text(source)
    command=shlex.split(line)
    obj=command[command.index('-o')+1]
    command[command.index('-o')+1]=str(temp/'sim.o')
    command[command.index('-c')+1]=str(test)
    if '-MF' in command: command[command.index('-MF')+1]=str(temp/'sim.d')
    subprocess.run(command,cwd=build,check=True)
    link=shlex.split(commands[-1].split('&&')[1].strip())
    link[link.index(obj)]=str(temp/'sim.o')
    link[link.index('-o')+1]=str(temp/'sim')
    subprocess.run(link,cwd=build,check=True)
    subprocess.run([str(temp/'sim'),'--cd-test',str(output)],check=True,
        env=dict(os.environ,SDL_VIDEODRIVER='dummy',SDL_RENDER_DRIVER='software'),timeout=25)
