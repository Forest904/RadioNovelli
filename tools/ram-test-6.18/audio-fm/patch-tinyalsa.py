"""Fix TinyALSA 2.0.0 RW playback with SYNC_PTR fallback (RAM test)."""
from pathlib import Path
import sys

p = Path(sys.argv[1]) / 'src/pcm.c'
s = p.read_text()
old = 'int pcm_state(struct pcm *pcm)\n{\n    int err = pcm_sync_ptr(pcm, 0);'
new = ('int pcm_state(struct pcm *pcm)\n{\n'
       '    int err = pcm_sync_ptr(pcm, SNDRV_PCM_SYNC_PTR_APPL | SNDRV_PCM_SYNC_PTR_AVAIL_MIN);')
if new not in s:
    assert s.count(old) == 1, 'Unexpected TinyALSA source; inspect before patching'
    p.write_text(s.replace(old, new))
