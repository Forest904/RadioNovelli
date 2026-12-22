"""Package the U27 app and U24-derived Linux image offline; never deploy."""
import argparse
import gzip
import hashlib
import importlib.util
import json
import shutil
import stat
import subprocess
import sys
from pathlib import Path

def sha(path):
    return hashlib.sha256(path.read_bytes()).hexdigest()

def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--app', type=Path, required=True)
    parser.add_argument('--output', type=Path, required=True)
    args = parser.parse_args()
    source = Path(__file__).resolve().parents[1]
    repo = source.parent
    baseline = repo / 'firmware/ui-prototype/evidence-u24/system'
    expected = {
        'zImage': 'e5476c7bb34261ea1286e6dc144d155e40de0ac3e4d5a9dd97b50dc643e58d92',
        'board.dtb': '196dcfd22012946839b132e701fdde6f23b36d3c5ee52ad56b73bcef81fa6547',
        'initramfs.cpio.gz': 'b2ad320644eeac7972dff21c9c74dfd3d527384c85cdcfd7787fa81bf1dfae78',
    }
    for name, value in expected.items():
        assert sha(baseline / name) == value, f'Installed U24 baseline mismatch: {name}'
    spec = importlib.util.spec_from_file_location('persistent', source / 'packaging/package-persistent.py')
    persistent = importlib.util.module_from_spec(spec); spec.loader.exec_module(persistent)
    before = persistent.entries(baseline / 'initramfs.cpio.gz')
    required = ['init', 'usr/bin/radio4g-app', 'usr/bin/radio4g-boot',
                'usr/bin/bluetoothd', 'usr/bin/bluetoothctl', 'usr/bin/bluealsa',
                'usr/bin/btmgmt', 'usr/bin/aplay', 'lib/firmware/ti-connectivity/TIInit_11.8.32.bts']
    for name in required:
        assert name in before, name
    out = args.output.resolve()
    out.mkdir(parents=True, exist_ok=False)
    overlay = out / 'overlay/usr/bin'
    overlay.mkdir(parents=True)
    scripts = {'app.sh': 'radio4g-app', 'bluetooth-services.sh': 'radio4g-bluetooth',
               'data.sh': 'radio4g-data'}
    for origin, destination in scripts.items():
        shutil.copyfile(source / 'packaging/persistent' / origin, overlay / destination)
    subprocess.run([sys.executable, str(repo / 'tools/ram-test-6.18/common/repack-initramfs.py'),
                    '--base', str(baseline / 'initramfs.cpio.gz'),
                    '--payload-dir', str(out / 'overlay'), '--output', str(out / 'system')], check=True)
    after = persistent.entries(out / 'system/initramfs.cpio.gz')
    preserved = [name for name in before if name not in ('usr/bin/radio4g-app',)]
    assert all(after.get(name) == before[name] for name in preserved), 'Unexpected initramfs change'
    for name in ['zImage', 'board.dtb', 'kernel.config']:
        assert sha(out / 'system' / name) == sha(baseline / name), name
    for name in scripts.values():
        assert name == 'radio4g-app' or f'usr/bin/{name}' in after
    app = out / 'app'; app.mkdir()
    shutil.copyfile(args.app, app / 'radio4g-ui')
    apphash = sha(app / 'radio4g-ui')
    (app / 'SHA256SUMS').write_text(f'{apphash}  radio4g-ui\n')
    (app / 'radio4g-ui.gz').write_bytes(gzip.compress(args.app.read_bytes(), mtime=0))
    data = args.app.read_bytes()
    for n, offset in enumerate(range(0, len(data), 350000)):
        (app / f'part{n}.gz').write_bytes(gzip.compress(data[offset:offset+350000], mtime=0))
    boot_hash = sha(out / 'system/initramfs.cpio.gz')
    boot_files = {name: sha(out / 'system' / name) for name in ('zImage', 'board.dtb', 'initramfs.cpio.gz')}
    stage = f'''#!/bin/sh
# Stage only the identified p10 boot trio. Boot environment remains unchanged.
set -eu
bundle=${{1:?verified U27 initramfs file required}}
old=/persist/boot/u24-b2ad320644ee
new=/persist/boot/u27-{boot_hash[:12]}
[ "$(cat /sys/class/block/mmcblk2/device/cid)" = 150100384753443452137c5b58e83400 ]
[ "$(cat /sys/class/block/mmcblk2p10/start)" = 3272704 ]
[ "$(cat /sys/class/block/mmcblk2p10/size)" = 716800 ]
blkid /dev/mmcblk2p10 | grep -Fq 'UUID="0d52e73e-cf1f-43d0-a574-ae29aab6fb90"'
grep -q '^/dev/mmcblk2p10 /persist ext4 ro,' /proc/mounts
[ "$(cat /persist/radio4g-layout)" = radio4g-u28a-v1 ]
[ ! -e "$new" ]
echo '{expected['initramfs.cpio.gz']}  '"$old/initramfs.cpio.gz" | sha256sum -c -
'''
    for name in ('zImage', 'board.dtb'):
        stage += f'echo "{boot_files[name]}  $old/{name}" | sha256sum -c -\n'
    stage += f'echo "{boot_hash}  $bundle" | sha256sum -c -\n'
    stage += '''radio4g-app stop
mount -o remount,rw /persist
finish() { sync; mount -o remount,ro /persist; }
trap finish EXIT
mkdir "$new"
cp "$old/zImage" "$new/zImage"
cp "$old/board.dtb" "$new/board.dtb"
cp "$bundle" "$new/initramfs.cpio.gz"
finish
trap - EXIT
'''
    for name, value in boot_files.items():
        stage += f'echo "{value}  $new/{name}" | sha256sum -c -\n'
    stage += 'grep -q \'^/dev/mmcblk2p10 /persist ext4 ro,\' /proc/mounts\n'
    stage += 'echo "U27_STAGED boot=/boot/u27-' + boot_hash[:12] + ' bootloader=unchanged p10=ro"\n'
    (out / 'stage-u27.sh').write_bytes(stage.encode('ascii'))
    manifest = {
        'milestone': 'U27', 'live_validated': False, 'installed': False,
        'source_head': subprocess.check_output(['git', 'rev-parse', 'HEAD'], cwd=repo, text=True).strip(),
        'app_sha256': apphash, 'initramfs_sha256': boot_hash,
        'boot_files': boot_files,
        'baseline_u24': expected,
        'target': {'linux_device': '/dev/mmcblk2p10', 'cid': '150100384753443452137c5b58e83400',
                   'start_sector': 3272704, 'sectors': 716800,
                   'uuid': '0d52e73e-cf1f-43d0-a574-ae29aab6fb90'},
        'changed_initramfs_entries': ['usr/bin/radio4g-app', 'usr/bin/radio4g-bluetooth', 'usr/bin/radio4g-data'],
        'recovery': 'U-Boot bootcmd_rescue from p6; archived U24 boot directory and YMODEM RAM',
        'source_files': {str(p.relative_to(repo)): sha(p) for p in sorted(source.rglob('*'))
                         if p.is_file() and not any(x in p.parts for x in ('__pycache__', 'node_modules'))},
    }
    (out / 'manifest.json').write_text(json.dumps(manifest, indent=2) + '\n')
    (out / 'SHA256SUMS').write_text(''.join(
        f'{sha(p)}  {p.relative_to(out).as_posix()}\n' for p in sorted(out.rglob('*'))
        if p.is_file() and p.name != 'SHA256SUMS'))
    print(json.dumps({'bundle': str(out), 'app_sha256': apphash, 'initramfs_sha256': boot_hash}, indent=2))

if __name__ == '__main__':
    main()
