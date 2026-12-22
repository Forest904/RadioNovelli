"""Prepare U26 rescue and U28a candidate; never select or write a block device."""
import argparse
import gzip
import hashlib
import json
from pathlib import Path
import shutil
import subprocess
import sys


def entries(path):
    data = gzip.decompress(path.read_bytes())
    result, offset = {}, 0
    while True:
        if data[offset:offset + 6] != b'070701':
            raise ValueError('Expected newc')
        h = [int(data[offset + 6 + i * 8:offset + 14 + i * 8], 16) for i in range(13)]
        name = data[offset + 110:offset + 109 + h[11]].decode().removeprefix('./')
        offset = (offset + 110 + h[11] + 3) & ~3
        content = data[offset:offset + h[6]]
        offset = (offset + h[6] + 3) & ~3
        if name == 'TRAILER!!!':
            return result
        result[name] = (h[1], content, h[9], h[10])


def digest(path):
    return hashlib.sha256(path.read_bytes()).hexdigest()


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--app', type=Path, required=True)
    parser.add_argument('--receiver', type=Path, required=True)
    parser.add_argument('--output', type=Path, required=True)
    args = parser.parse_args()
    source = Path(__file__).resolve().parents[1]
    repo = source.parent
    base = repo / 'firmware/ram-test-6.18/artifacts-ram13q-bluetooth-bondable'
    expected = {
        'zImage': '766b72f1b7d2858c7fcbe483205ef3ad40524f7e1ee05b6ba39dd4c939d4ea0d',
        'board.dtb': '2cd613c87928c3ac28d5fb6b61e6a038c843b12220f8f20d438f52666037a47b',
        'kernel.config': 'e1ea4320cef1de874eb40ea98672258ce0bd935e6d2ff74fe6e713115704657c',
        'initramfs.cpio.gz': '8d12ce7a6973f27f8685af52a72ec940456d43133d882f39a7e027b4d344cdf7',
    }
    for name, sha in expected.items():
        assert digest(base / name) == sha, name
    before = entries(base / 'initramfs.cpio.gz')
    output = args.output.resolve()
    # Refuse stale payloads or accidental overwrite of a baseline.
    output.mkdir(parents=True, exist_ok=False)
    payload = output / 'overlay'
    bins = payload / 'usr/bin'
    bins.mkdir(parents=True)
    for filename, dest in [('inventory.sh', 'radio4g-inventory'), ('boot.sh', 'radio4g-boot'),
                           ('app.sh', 'radio4g-app'), ('install.sh', 'radio4g-install')]:
        shutil.copyfile(source / 'packaging/persistent' / filename, bins / dest)
    shutil.copyfile(args.app, bins / 'radio4g-ui')
    shutil.copyfile(source / 'scripts/development/run-ram.sh', bins / 'radio4g-ui-run')
    shutil.copyfile(args.receiver, bins / 'radio4g-rx')
    init = before['init'][1].decode()
    anchor = 'exec /bin/sh </dev/console >/dev/console 2>&1'
    assert init.count(anchor) == 1
    init = init.replace(anchor, 'radio4g-boot || echo "U28A_BOOT_FAILED: recovery console available"\n' + anchor)
    (payload / 'init').write_text(init)
    subprocess.run([sys.executable, str(repo / 'tools/ram-test-6.18/common/repack-initramfs.py'),
                    '--base', str(base / 'initramfs.cpio.gz'), '--payload-dir', str(payload),
                    '--output', str(output / 'system')], check=True)
    after = entries(output / 'system/initramfs.cpio.gz')
    changed = [name for name in before if before[name] != after.get(name)]
    assert changed == ['init'], changed
    for name in ('zImage', 'board.dtb', 'kernel.config'):
        assert digest(output / 'system' / name) == expected[name]
    apphash = digest(args.app)
    app = output / 'app'
    app.mkdir()
    shutil.copyfile(args.app, app / 'radio4g-ui')
    (app / 'SHA256SUMS').write_text(f'{apphash}  radio4g-ui\n')
    # Small independently verified chunks fit the existing serial transport timeout.
    data = args.app.read_bytes()
    for n, offset in enumerate(range(0, len(data), 350000)):
        (app / f'part{n}.gz').write_bytes(gzip.compress(data[offset:offset + 350000], mtime=0))
    licenses = output / 'licenses'
    licenses.mkdir()
    shutil.copyfile(repo / 'firmware/ui-prototype/deps/DejaVu-LICENSE.txt', licenses / 'DejaVu-LICENSE.txt')
    shutil.copyfile(args.app.parent / '_deps/lvgl-src/LICENCE.txt', licenses / 'LVGL-LICENSE.txt')
    shutil.copyfile(args.receiver.parent / 'BusyBox-LICENSE.txt', licenses / 'BusyBox-LICENSE.txt')
    report = {
        'baseline': base.name, 'unchanged_baseline_entries': len(before) - 1,
        'changed_entries': changed, 'added_entries': sorted(set(after) - set(before)),
        'app_sha256': apphash, 'target_partition': None, 'live_validated': False,
        'peripherals': {
            'audio_fm': 'ram13q inherited tools, TinyALSA and modules byte-identical; U10 remains open',
            'wifi_bluetooth': 'ram13q firmware, libraries, services and tools byte-identical',
            'display_touch_controls': 'ram13q drivers unchanged; current UI separately built',
            'microsd_cd': 'ram13q inherited Module 4 tools byte-identical; live integrated regression required',
            'rtc_ina226': 'kernel and DTB unchanged; no new qualification',
        },
        'baseline_files': sorted(before),
    }
    (output / 'preservation.json').write_text(json.dumps(report, indent=2) + '\n')
    install_files = ['system/zImage', 'system/initramfs.cpio.gz', 'system/board.dtb',
                     'app/radio4g-ui', 'app/SHA256SUMS',
                     'licenses/DejaVu-LICENSE.txt', 'licenses/LVGL-LICENSE.txt', 'licenses/BusyBox-LICENSE.txt']
    (output / 'INSTALL-SHA256SUMS').write_text(''.join(f'{digest(output / p)}  {p}\n' for p in install_files))
    files = sorted(p for p in output.rglob('*') if p.is_file())
    (output / 'SHA256SUMS').write_text(''.join(f'{digest(p)}  {p.relative_to(output).as_posix()}\n' for p in files))
    print(f'PASS: {len(before)-1} baseline entries unchanged; candidate {apphash}; target unselected')


if __name__ == '__main__':
    main()
