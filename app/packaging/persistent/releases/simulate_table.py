"""Exercise reviewed MBR/EBR sector images on a new sparse local disk file."""
import argparse
from pathlib import Path
import re
import subprocess

from table_plan import DISK_SECTORS, POSITIONS


def write_sectors(path, sectors):
    with path.open('r+b', buffering=0) as disk:
        for index, position in enumerate(POSITIONS):
            disk.seek(position * 512)
            disk.write(sectors[index * 512:(index + 1) * 512])


def inspect(path):
    result = subprocess.run(['sfdisk', '--dump', str(path)], text=True,
                            capture_output=True, check=True)
    return result.stdout


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('table_dir', type=Path)
    parser.add_argument('image', type=Path)
    args = parser.parse_args()
    if args.image.exists() or args.image.is_symlink():
        raise ValueError('Simulation image must be a new path')
    before = (args.table_dir / 'before.bin').read_bytes()
    after = (args.table_dir / 'after.bin').read_bytes()
    if len(before) != len(after) or len(before) != len(POSITIONS) * 512:
        raise ValueError('Table sectors missing')
    with args.image.open('xb') as image:
        image.truncate(DISK_SECTORS * 512)
    try:
        write_sectors(args.image, before)
        old = inspect(args.image)
        write_sectors(args.image, after)
        new = inspect(args.image)
        write_sectors(args.image, before)
        restored = inspect(args.image)
        if old != restored:
            raise AssertionError('Inverse table dump differs')
        for start, size in ((3272704, 716800), (3997696, 10883072)):
            if not re.search(rf'start=\s*{start},\s*size=\s*{size}\b', old):
                raise AssertionError(f'Old sfdisk geometry missing: {start}/{size}\n{old}')
        for start, size in ((3272704, 4194304), (7475200, 7405568)):
            if not re.search(rf'start=\s*{start},\s*size=\s*{size}\b', new):
                raise AssertionError(f'New sfdisk geometry missing: {start}/{size}\n{new}')
        print('BEFORE\n' + old + 'AFTER\n' + new + 'RESTORE_MATCH=1')
    finally:
        args.image.unlink()


if __name__ == '__main__':
    main()
