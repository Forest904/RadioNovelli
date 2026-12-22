"""Offline geometry proposal only. Never emits partition-writing commands."""
import argparse
import json
from pathlib import Path

CID = '150100384753443452137d1358903400'
P10_UUID = '0d52e73e-cf1f-43d0-a574-ae29aab6fb90'
P4_UUID = '436b6660-170a-4ad0-b345-cf950b83b59f'
OLD = {'p10': {'start': 3272704, 'sectors': 716800},
       'p4': {'start': 3997696, 'sectors': 10883072}}


def propose(mib=1024):
    if mib not in (1024, 2048):
        raise ValueError('Reviewed proposals are 1024 or 2048 MiB')
    delta = mib * 2048 - OLD['p10']['sectors']
    new = {'p10': {'start': OLD['p10']['start'], 'sectors': mib * 2048},
           'p4': {'start': OLD['p4']['start'] + delta,
                  'sectors': OLD['p4']['sectors'] - delta}}
    return {'schema': 1, 'status': 'PROPOSAL_NOT_EXECUTABLE', 'sector_bytes': 512,
            'cid': CID, 'uuids_to_preserve': {'p10': P10_UUID, 'p4': P4_UUID},
            'observed_reference': OLD, 'proposed': new,
            'gap_sectors': 8192, 'p4_end_exclusive': 14880768,
            'p10_growth_mib': delta // 2048,
            'requires': ['fresh complete partition table including extended/EBR chain',
                         'p4 used blocks, features, minimum size and preserved file inventory',
                         'verified external backups and RAM recovery test',
                         'geometry-aware boot/UI/Camera/Microphone and rollback build',
                         'review of exact migration and restoration procedure'],
            'automatic_resize': False, 'legacy_bundles_geometry_compatible': False}


def budget(boot_app=36 * 1024**2, runtime=194609152, slots=3):
    # Three retained releases PLUS incoming transaction, all different runtimes.
    reserve = 128 * 1024**2
    recovery = 32 * 1024**2
    required = (slots + 1) * (boot_app + runtime) + reserve + recovery
    return {'retained_releases': slots, 'incoming_transactions': 1,
            'max_distinct_runtimes_during_update': slots + 1,
            'boot_app_bytes_per_release': boot_app, 'runtime_bytes_each': runtime,
            'reserve_bytes': reserve, 'external_recovery_bytes': recovery, 'required_bytes': required,
            'fits_1gib_raw': required < 1024**3,
            'note': 'Use actual statvfs available blocks, metadata and pinned recovery budget before admission'}


def main():
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument('--mib', type=int, default=1024)
    args = p.parse_args()
    print(json.dumps({'layout': propose(args.mib), 'budget': budget()}, indent=2))


if __name__ == '__main__':
    main()
