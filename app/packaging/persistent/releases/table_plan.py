"""Review the observed DOS table and build local before/after sector images.

Input is the seven 512-byte sectors captured in MBR/EBR chain order. This
tool never opens a block device and emits no live write command.
"""
import argparse
import hashlib
import json
from pathlib import Path
import struct

POSITIONS = (0, 81920, 2181120, 3231744, 3250176, 3264512, 3270656)
SOURCE_SHA256 = '586d293650ec2b921626ec2caad5989f19b0e5b5a672292de7d89e8d64defcab'
DISK_SECTORS = 15269888
OLD = ((3, 0, 2, 0x05, 81920, 3915776),
       (4, 0, 3, 0x83, 3997696, 10883072),
       (9, 5, 1, 0x05, 3188736, 718848),
       (10, 6, 0, 0x83, 2048, 716800))
NEW = {3: (7393280,), 4: (7475200, 7405568),
       9: (4196352,), 10: (4194304,)}


def sha(data):
    return hashlib.sha256(data).hexdigest()


def entry(data, sector_index, entry_index):
    offset = sector_index * 512 + 446 + entry_index * 16
    return data[offset:offset + 16], offset


def transform(before):
    if len(before) != 512 * len(POSITIONS) or sha(before) != SOURCE_SHA256:
        raise ValueError('Observed table sector length/hash mismatch')
    after = bytearray(before)
    changes = []
    for label, sector_index, entry_index, part_type, start, size in OLD:
        raw, offset = entry(before, sector_index, entry_index)
        actual_start, actual_size = struct.unpack_from('<II', raw, 8)
        if raw[4] != part_type or (actual_start, actual_size) != (start, size):
            raise ValueError(f'Unexpected partition/EBR entry {label}')
        replacement = NEW[label]
        if label == 4:
            struct.pack_into('<II', after, offset + 8, *replacement)
        else:
            struct.pack_into('<I', after, offset + 12, replacement[0])
        changes.append({'entry': label, 'sector': POSITIONS[sector_index],
                        'entry_index': entry_index, 'old_start_relative': start,
                        'old_sectors': size,
                        'new_start_relative': replacement[0] if label == 4 else start,
                        'new_sectors': replacement[-1]})
    for index in range(len(POSITIONS)):
        sector = before[index * 512:(index + 1) * 512]
        if sector[510:512] != b'\x55\xaa':
            raise ValueError(f'Missing DOS signature at {POSITIONS[index]}')
    # No bytes beyond the four reviewed 32-bit fields may change.
    allowed = set()
    for label, sector_index, entry_index, *_ in OLD:
        _, offset = entry(before, sector_index, entry_index)
        allowed.update(range(offset + (8 if label == 4 else 12), offset + 16))
    changed_bytes = {i for i, (a, b) in enumerate(zip(before, after)) if a != b}
    if not changed_bytes <= allowed:
        raise AssertionError('Unexpected table bytes changed')
    if 3272704 + 4194304 + 8192 != 7475200:
        raise AssertionError('Gap mismatch')
    if 7475200 + 7405568 != 14880768 or 14880768 > DISK_SECTORS:
        raise AssertionError('p4 end mismatch')
    if 81920 + 7393280 != 7475200 or 3270656 + 4196352 != 7467008:
        raise AssertionError('Extended/EBR boundary mismatch')
    reversed_table = bytearray(after)
    for label, sector_index, entry_index, _, start, size in OLD:
        _, offset = entry(before, sector_index, entry_index)
        if label == 4:
            struct.pack_into('<II', reversed_table, offset + 8, start, size)
        else:
            struct.pack_into('<I', reversed_table, offset + 12, size)
    if reversed_table != before:
        raise AssertionError('Local table reversal differs from captured sectors')
    return bytes(after), changes


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('captured', type=Path)
    parser.add_argument('output', type=Path)
    args = parser.parse_args()
    if args.captured.is_block_device() or args.output.exists():
        raise ValueError('Input must be a file and output must be new')
    before = args.captured.read_bytes()
    after, changes = transform(before)
    args.output.mkdir(parents=True)
    (args.output / 'before.bin').write_bytes(before)
    (args.output / 'after.bin').write_bytes(after)
    changed_sectors = {}
    for index, position in enumerate(POSITIONS):
        old_sector = before[index * 512:(index + 1) * 512]
        new_sector = after[index * 512:(index + 1) * 512]
        if old_sector != new_sector:
            (args.output / f'sector-{position}-before.bin').write_bytes(old_sector)
            (args.output / f'sector-{position}-after.bin').write_bytes(new_sector)
            changed_sectors[position] = {'before_sha256': sha(old_sector),
                                         'after_sha256': sha(new_sector)}
    report = {'status': 'OFFLINE_TABLE_PROPOSAL_NOT_EXECUTABLE',
              'sector_positions': POSITIONS, 'disk_sectors': DISK_SECTORS,
              'before_sha256': sha(before), 'after_sha256': sha(after),
              'changed_sectors': changed_sectors,
              'reversal_matches': True,
              'changes': changes}
    (args.output / 'report.json').write_text(json.dumps(report, indent=2) + '\n')
    print(json.dumps(report, indent=2))


if __name__ == '__main__':
    main()
