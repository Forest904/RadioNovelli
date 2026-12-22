"""Run the static ARM maintenance tools under QEMU on a fresh local file."""
import argparse
from pathlib import Path
import subprocess
import tempfile


def call(binary, *args):
    subprocess.run(['qemu-arm', str(binary), *map(str, args)], check=True)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('bin_dir', type=Path)
    args = parser.parse_args()
    tools = {name: (args.bin_dir / name).resolve()
             for name in ('mke2fs', 'e2fsck', 'resize2fs', 'dumpe2fs')}
    if any(not path.is_file() for path in tools.values()):
        raise ValueError('Missing ARM tool')
    with tempfile.TemporaryDirectory(prefix='radio4g-arm-ext4-') as folder:
        image = Path(folder) / 'partition.img'
        with image.open('xb') as file:
            file.truncate(64 * 1024 * 1024)
        call(tools['mke2fs'], '-F', '-q', '-t', 'ext4', '-U',
             '0d52e73e-cf1f-43d0-a574-ae29aab6fb90', image)
        call(tools['e2fsck'], '-fn', image)
        call(tools['dumpe2fs'], '-h', image)
        with image.open('r+b') as file:
            file.truncate(128 * 1024 * 1024)
        call(tools['resize2fs'], image)
        call(tools['e2fsck'], '-fn', image)
        call(tools['resize2fs'], image, '64M')
        call(tools['e2fsck'], '-fn', image)
    print('ARM_EXT4_QEMU_PASS create=1 grow=1 shrink=1 fsck=1')


if __name__ == '__main__':
    main()
