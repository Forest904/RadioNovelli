"""Validate a HOST JSON transcription of a future read-only disk audit.

Input fields: cid, sector_bytes, disk_sectors, table_type ('dos'/'gpt'),
partitions [{number,start,sectors,kind ('data'/'extended'),uuid}],
p4_used_bytes, evidence_sha256. Does not accept audit as resize authorization.
"""
import argparse
import json
from pathlib import Path
import re
from layout import propose, CID, P4_UUID, P10_UUID, OLD


def assess(audit, mib):
    if audit['cid'] != CID or audit['sector_bytes'] != 512:
        raise ValueError('Wrong target or sector size')
    if audit['table_type'] not in ('dos', 'gpt'):
        raise ValueError('Unknown partition table')
    if not re.fullmatch('[0-9a-f]{64}', audit['evidence_sha256']):
        raise ValueError('Audit evidence hash required')
    if type(audit['disk_sectors']) is not int or audit['disk_sectors'] <= 0:
        raise ValueError('Disk capacity missing')
    parts = {}
    for p in audit['partitions']:
        if p['number'] in parts: raise ValueError('Duplicate partition')
        if p['kind'] not in ('data','extended'): raise ValueError('Unknown partition kind')
        if any(type(p[k]) is not int or p[k] <= 0 for k in ('number','start','sectors')):
            raise ValueError('Invalid geometry')
        if p['start'] + p['sectors'] > audit['disk_sectors']: raise ValueError('Outside disk')
        parts[p['number']] = p
    for number, uuid in ((10,P10_UUID),(4,P4_UUID)):
        p = parts[number]
        if p['uuid'] != uuid or {k:p[k] for k in ('start','sectors')} != OLD['p'+str(number)]:
            raise ValueError('Observed geometry/UUID changed; replan required')
        if p['kind'] != 'data': raise ValueError('Invalid target partition')
    leaves = [p for p in parts.values() if p['kind']=='data']
    def overlap(a,b): return max(a['start'],b['start']) < min(a['start']+a['sectors'],b['start']+b['sectors'])
    for i,p in enumerate(leaves):
        if any(overlap(p,q) for q in leaves[i+1:]): raise ValueError('Overlapping data partitions')
    proposal = propose(mib)
    new = {n:dict(parts[n],**proposal['proposed']['p'+str(n)]) for n in (10,4)}
    for p in new.values():
        if p['start']+p['sectors'] > audit['disk_sectors']: raise ValueError('Proposed boundary outside disk')
        if any(overlap(p,q) for q in leaves if q['number'] not in (4,10)):
            raise ValueError('Proposal overlaps another preserved partition')
    extended = [p for p in parts.values() if p['kind']=='extended']
    container = None
    if audit['table_type']=='dos':
        if len(extended)!=1: raise ValueError('Expected exactly one extended container for p10')
        container=extended[0]
        if container['number'] > 4: raise ValueError('Invalid extended partition number')
        for p in leaves:
            inside=(container['start'] <= p['start'] and
                    container['start']+container['sectors'] >= p['start']+p['sectors'])
            if p['number'] > 4 and not inside: raise ValueError('Logical partition outside container')
            if p['number'] <= 4 and overlap(container,p): raise ValueError('Primary overlaps extended container')
        if not (container['start'] <= parts[10]['start'] and
                container['start']+container['sectors'] >= parts[10]['start']+parts[10]['sectors']):
            raise ValueError('p10 outside extended container')
    used = audit['p4_used_bytes']
    if type(used) is not int or used < 0: raise ValueError('p4 usage missing')
    available_geometry = new[4]['sectors']*512
    result = {'status':'AUDIT_REVIEW_ONLY_NOT_EXECUTABLE', 'proposal':proposal,
              'audit_evidence_sha256':audit['evidence_sha256'],
              'preserved_partition_numbers': sorted(n for n in parts if n not in (4,10) and parts[n]['kind']=='data'),
              'p4_used_bytes':used, 'p4_new_partition_bytes':available_geometry,
              'p4_usage_fits_raw_geometry':used < available_geometry,
              'extended_container':container,
              'requires_container_end_review':bool(container and container['start']+container['sectors'] < new[10]['start']+new[10]['sectors']),
              'execution_authorized':False,
              'remaining_gates':['verify table dump against all raw MBR/EBRs or GPT headers',
                'used bytes do not prove minimum ext4 shrink size or metadata compatibility',
                'backup verification and independent restore rehearsal',
                'review move/recreate p4 procedure preserving all data',
                'geometry-aware candidate and recovery before changing any sector']}
    if not result['p4_usage_fits_raw_geometry']:
        raise ValueError('p4 data cannot fit proposed partition')
    return result


if __name__=='__main__':
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument('audit',type=Path);p.add_argument('--mib',type=int,default=2048)
    a=p.parse_args();print(json.dumps(assess(json.loads(a.audit.read_text()),a.mib),indent=2))
