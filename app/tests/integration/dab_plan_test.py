"""Planning data is not a station database or a T4B channel-index table."""
import json
from pathlib import Path

plan=json.loads((Path(__file__).resolve().parents[2]/'src/services/dab-plan-v1.json').read_text())
blocks=plan['blocks_khz']
assert list(blocks)==[f'{channel}{letter}' for channel in range(5,13) for letter in 'ABCD']
assert len(set(blocks.values()))==32
assert list(blocks.values())==sorted(blocks.values())
assert all(174000<value<230000 for value in blocks.values())
for profile in plan['profiles'].values():
    assert set(profile['priority_blocks'])<=blocks.keys()
    assert len(set(profile['priority_blocks']))==len(profile['priority_blocks'])
assert '8B' not in plan['profiles']['roma_rm']['priority_blocks']
adapter=plan['t4b_adapter']
assert adapter['range_indices']==[0,40]
assert not adapter['block_to_index_mapping_verified']
assert set(adapter['vendor_table_indices'])==set(blocks)
assert adapter['vendor_table_indices']['12D']==34
assert 21 not in adapter['vendor_table_indices'].values()
assert not adapter['profile_order_supported']
assert not adapter['full_scan_requires_profile_network_gps']
# Non-Roman hints remain data, never a whitelist or locally observed service.
for hints in ([],['7C','7D','8A'],['7C','7D','7A']):
    assert set(hints)<=blocks.keys()
    assert adapter['range_indices']==[0,40]
print('PASS planning resource; no services, RF or per-block tuning inferred')
