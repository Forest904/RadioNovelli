"""Patch one verified v15-era source copy for the new radio and 2 GiB layout.

The checkout must be an extracted d5063b4 archive under firmware; no Git
baseline, historical builder or original release is modified.
"""
import argparse
import hashlib
import json
from pathlib import Path

ORIGINAL = 'f442f25da54182cc462046e67ef4c9c9d632a4cde7571a02ce5d32cbe67a46a4'
REPLACEMENTS = (
    ('150100384753443452137c5b58e83400', '150100384753443452137d1358903400', 2),
    ('"716800"', '"4194304"', 1),
    ('"3997696"', '"7475200"', 1),
    ('"10883072"', '"7405568"', 1),
    ('"radio4g-u28a-v1"', '"radio4g-u28a-v2-2gib"', 1),
    ('0x20,0x50,0x95,0x7e,0xf7,0x03,0x45,0x05,\n        0x9f,0x4c,0x41,0x04,0x7b,0xf8,0xf2,0xc6',
     '0x43,0x6b,0x66,0x60,0x17,0x0a,0x4a,0xd0,\n        0xb3,0x45,0xcf,0x95,0x0b,0x83,0xb5,0x9f', 1),
)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('source_root', type=Path)
    args = parser.parse_args()
    file = args.source_root / 'tools/prototype-ui/platform/persistent_state.c'
    original = file.read_bytes()
    if hashlib.sha256(original).hexdigest() != ORIGINAL:
        raise ValueError('Unexpected historical source; refusing patch')
    text = original.decode()
    for old, new, count in REPLACEMENTS:
        if text.count(old) != count:
            raise ValueError(f'Expected {count} occurrence(s) of {old!r}')
        text = text.replace(old, new)
    file.write_text(text, newline='\n')
    report = {'source_commit': 'd5063b4', 'original_sha256': ORIGINAL,
              'patched_sha256': hashlib.sha256(file.read_bytes()).hexdigest(),
              'layout': 'proposed-2gib', 'cid': '150100384753443452137d1358903400',
              'p4_uuid': '436b6660-170a-4ad0-b345-cf950b83b59f',
              'scope': 'persistent_state.c only; separate copied source'}
    (args.source_root / 'storage-bridge-source.json').write_text(json.dumps(report, indent=2) + '\n')
    print(json.dumps(report, indent=2))


if __name__ == '__main__':
    main()
