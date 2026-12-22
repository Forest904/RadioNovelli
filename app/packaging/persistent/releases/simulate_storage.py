"""Local loop-only ext4 migration and inverse rehearsal; run as WSL root.

Creates a fresh sparse image under /tmp, never accepts a device path, and
detaches its own loop device before removing the image.
"""
import argparse
import os
from pathlib import Path
import subprocess
import tempfile
import time

from table_plan import DISK_SECTORS, POSITIONS, SOURCE_SHA256, sha

P10_UUID = '0d52e73e-cf1f-43d0-a574-ae29aab6fb90'
P4_UUID = '436b6660-170a-4ad0-b345-cf950b83b59f'


def run(*args, capture=False):
    result = subprocess.run(args, check=True, text=True, capture_output=capture)
    return result.stdout.strip() if capture else None


def table_to_image(image, sectors):
    with image.open('r+b', buffering=0) as disk:
        for index, position in enumerate(POSITIONS):
            disk.seek(position * 512)
            disk.write(sectors[index * 512:(index + 1) * 512])
        os.fsync(disk.fileno())


def attach(image, expected_p10, expected_p4):
    loop = Path(run('losetup', '--find', '--show', '--partscan', str(image), capture=True))
    try:
        if not str(loop).startswith('/dev/loop') or run('losetup', '-nO', 'BACK-FILE', str(loop), capture=True) != str(image):
            raise RuntimeError('Loop backing file mismatch')
        p10 = Path(str(loop) + 'p10')
        p4 = Path(str(loop) + 'p4')
        for _ in range(30):
            if p10.exists() and p4.exists():
                break
            time.sleep(0.1)
        if not p10.exists() or not p4.exists():
            raise RuntimeError('Loop partitions not detected')
        if int(run('blockdev', '--getsz', str(p10), capture=True)) != expected_p10:
            raise RuntimeError('Loop p10 size mismatch')
        if int(run('blockdev', '--getsz', str(p4), capture=True)) != expected_p4:
            raise RuntimeError('Loop p4 size mismatch')
        return loop, p10, p4
    except BaseException:
        run('losetup', '--detach', str(loop))
        raise


def check_fs(partition, uuid):
    run('e2fsck', '-fn', str(partition))
    observed = run('blkid', '-s', 'UUID', '-o', 'value', str(partition), capture=True)
    if observed != uuid:
        raise RuntimeError('Filesystem UUID mismatch')


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('table_dir', type=Path)
    args = parser.parse_args()
    if os.geteuid() != 0:
        raise PermissionError('Run as WSL root for local loop devices')
    before = (args.table_dir / 'before.bin').read_bytes()
    after = (args.table_dir / 'after.bin').read_bytes()
    if sha(before) != SOURCE_SHA256 or len(after) != len(before):
        raise ValueError('Unreviewed table images')
    with tempfile.TemporaryDirectory(prefix='radio4g-storage-sim-') as folder:
        root = Path(folder)
        image = root / 'emmc-user.img'
        with image.open('xb') as disk:
            disk.truncate(DISK_SECTORS * 512)
        mount_p10 = root / 'p10'
        mount_p4 = root / 'p4'
        mount_p10.mkdir()
        mount_p4.mkdir()
        loop = None
        try:
            table_to_image(image, before)
            loop, p10, p4 = attach(image, 716800, 10883072)
            run('mkfs.ext4', '-F', '-q', '-L', 'uppylite', '-U', P10_UUID, str(p10))
            run('mkfs.ext4', '-F', '-q', '-L', 'data', '-U', P4_UUID, str(p4))
            run('mount', str(p10), str(mount_p10))
            (mount_p10 / 'retained.txt').write_text('radio4g p10 rehearsal\n')
            run('umount', str(mount_p10))
            run('mount', str(p4), str(mount_p4))
            (mount_p4 / 'sacrificed.txt').write_text('old p4 rehearsal\n')
            run('umount', str(mount_p4))
            check_fs(p10, P10_UUID)
            check_fs(p4, P4_UUID)
        finally:
            if loop:
                run('losetup', '--detach', str(loop))
        table_to_image(image, after)
        loop = None
        try:
            loop, p10, p4 = attach(image, 4194304, 7405568)
            run('e2fsck', '-f', '-y', str(p10))
            run('resize2fs', str(p10))
            run('mkfs.ext4', '-F', '-q', '-L', 'data', '-U', P4_UUID, str(p4))
            check_fs(p10, P10_UUID)
            check_fs(p4, P4_UUID)
            run('mount', str(p10), str(mount_p10))
            if (mount_p10 / 'retained.txt').read_text() != 'radio4g p10 rehearsal\n':
                raise AssertionError('p10 file did not survive expansion')
            run('umount', str(mount_p10))
            run('mount', str(p4), str(mount_p4))
            if (mount_p4 / 'sacrificed.txt').exists():
                raise AssertionError('Sacrificed p4 data unexpectedly present')
            run('umount', str(mount_p4))
            run('e2fsck', '-f', '-y', str(p10))
            run('resize2fs', str(p10), '350M')
        finally:
            if loop:
                run('losetup', '--detach', str(loop))
        table_to_image(image, before)
        loop = None
        try:
            loop, p10, p4 = attach(image, 716800, 10883072)
            run('mkfs.ext4', '-F', '-q', '-L', 'data', '-U', P4_UUID, str(p4))
            check_fs(p10, P10_UUID)
            check_fs(p4, P4_UUID)
            run('mount', str(p10), str(mount_p10))
            if (mount_p10 / 'retained.txt').read_text() != 'radio4g p10 rehearsal\n':
                raise AssertionError('p10 file did not survive reversal')
            run('umount', str(mount_p10))
        finally:
            if loop:
                run('losetup', '--detach', str(loop))
        print('LOCAL_STORAGE_SIMULATION_PASS p10_grow=1 p4_recreate=1 inverse=1 old_p4_data_recovered=0')


if __name__ == '__main__':
    main()
