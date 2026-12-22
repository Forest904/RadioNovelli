"""Compile the production adapter against a controlled PCM worker, no hardware."""
from pathlib import Path
import subprocess
import tempfile
source=Path(__file__).resolve().parent
with tempfile.TemporaryDirectory() as temporary:
    root=Path(temporary)
    executable=root/'adapter-test'
    subprocess.run(['cc','-std=c11','-D_POSIX_C_SOURCE=200809L',
        '-Wall','-Wextra','-Werror','-UNDEBUG',
        '-I'+str(source.parent.parent),'-DBROWSER_PCM_DIRECTORY="'+str(root/'pcm-owner')+'"',
        str(source/'audio.c'),str(source.parent.parent/'src/platform/audio/web_audio.c'),
        str(source.parent.parent/'src/core/player/player.c'),str(source.parent.parent/'src/core/resources/resources.c'),
        str(source.parent.parent/'src/application/diagnostics/diagnostics.c'),
        str(source/'test_audio_adapter.c'),'-Wl,--wrap=chown','-Wl,--wrap=fstat',
        '-o',str(executable)],check=True)
    subprocess.run([str(executable)],check=True)
