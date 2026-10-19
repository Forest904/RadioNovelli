"""Compile the production adapter against a controlled PCM worker, no hardware."""
from pathlib import Path
import subprocess
import tempfile
source=Path(__file__).resolve().parent
with tempfile.TemporaryDirectory() as temporary:
    root=Path(temporary)
    executable=root/'adapter-test'
    subprocess.run(['cc','-std=c11','-Wall','-Wextra','-Werror','-UNDEBUG',
        '-I'+str(source.parent),'-DBROWSER_PCM_DIRECTORY="'+str(root/'pcm-owner')+'"',
        str(source/'audio.c'),str(source/'test_audio_adapter.c'),'-Wl,--wrap=chown',
        '-o',str(executable)],check=True)
    subprocess.run([str(executable)],check=True)
