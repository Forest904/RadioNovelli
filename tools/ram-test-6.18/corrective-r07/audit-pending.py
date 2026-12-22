#!/usr/bin/env python3
"""Offline evidence audit; never opens a radio device or network connection."""
import hashlib
import json
from pathlib import Path
import tarfile
import re

ROOT=Path(__file__).resolve().parents[3]
base=ROOT/'firmware/ui-prototype/r07-browser-mmc-20261103-03-delivery/bundle'
sha=lambda data: hashlib.sha256(data).hexdigest()
report={'baseline':'p4-2437d4cf858088d6','live':'NON ESEGUITO','captures':{},'preserved_sources':{}}
vendor=ROOT/'firmware/reference/keystone/demo-source/Form1.vb'
table=vendor.read_text().split('    Private freqindex() As Double = _')[1].split('}')[0]
frequencies=[round(float(n)*1000) for n in re.findall(r'\d+\.\d+',table)]
plan=json.loads((ROOT/'app/src/services/dab-plan-v1.json').read_text())
for block,index in plan['t4b_adapter']['vendor_table_indices'].items():
    assert frequencies[index]==plan['blocks_khz'][block],(block,index)
report['vendor_table']={'source_sha256':sha(vendor.read_bytes()),'band_iii_indices':frequencies[:41],
    'all_32_proposed_centers_in_full_range':True,'installed_mcu_mapping_live_verified':False}
for session in ('2026-10-09T-dab-r8-r9-live','r07-prototype1-live-20261029',
                'r07-collective-live-20261103-01b','r07-browser-mmc-followup-20261103-02-bt'):
    directory=ROOT/'firmware/evidence/serial'/session
    files=0
    for line in (directory/'SHA256SUMS').read_text().splitlines():
        expected,name=line.split(maxsplit=1)
        assert sha((directory/name.lstrip('*')).read_bytes())==expected,(session,name)
        files+=1
    log=(directory/'readable.log').read_bytes().decode('utf-8',errors='replace')
    observed=[line for line in log.splitlines() if any(token in line for token in (
        'RESULT fresh_dab_total=', 'SCAN status=', 'DAB_ENUM_COMPLETE count=',
        'Resource busy', 'U27_RECONNECT result=unavailable'))]
    report['captures'][session]={'manifest_files':files,'observed_lines':observed}
old=report['captures']['2026-10-09T-dab-r8-r9-live']['observed_lines']
assert any('fresh_dab_total=57' in line for line in old)
assert any('status=1' in line for line in old) and any('status=0' in line for line in old)
assert any('count=0 rf_scan=1' in line for line in report['captures']['r07-collective-live-20261103-01b']['observed_lines'])
with tarfile.open(base/'sources.tar.gz') as archive:
    for name in ('src/platform/tuner/fm_linux.c','src/services/radio/fm_sequence.c','src/platform/tuner/fm_board.c',
                 'src/platform/tuner/t4b_uart.c','src/platform/media/cd_audio.c','components/camera/daemon.c',
                 'components/microphone/hardware.c','components/browser/runtime.sh'):
        suffix='tools/prototype-ui/'+name.split('/')[1]+'/'+Path(name).name
        matches=[n for n in archive.getnames() if n.endswith(suffix)]
        assert len(matches)==1,(name,matches)
        data=archive.extractfile(matches[0]).read().replace(b'\r\n',b'\n')
        assert data==(ROOT/'app'/name).read_bytes().replace(b'\r\n',b'\n'),name
        report['preserved_sources'][name]=sha(data)
report['conclusion']='Historical fresh reception and new-unit empty DB are different contexts. Root cause remains unproven; no RF or codec claim from offline fixtures.'
print(json.dumps(report,indent=2))
