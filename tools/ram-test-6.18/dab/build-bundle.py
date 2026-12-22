"""Build a pinned U27-derived RAM DAB bundle offline. Never deploy."""
import argparse
import hashlib
import importlib.util
import json
from pathlib import Path
import shutil
import subprocess
import sys

def sha(p):
    return hashlib.sha256(p.read_bytes()).hexdigest()

def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--output', type=Path, required=True)
    parser.add_argument('--ui-bin', type=Path, required=True,
                        help='validated ARM radio4g-ui binary built from this source tree')
    args = parser.parse_args()
    source = Path(__file__).resolve().parent
    repo = source.parents[2]
    ui = repo / 'app'
    base = repo / 'firmware/ui-prototype/evidence-u27/bundle-r16/system'
    expected = {
        'zImage': 'e5476c7bb34261ea1286e6dc144d155e40de0ac3e4d5a9dd97b50dc643e58d92',
        'board.dtb': '196dcfd22012946839b132e701fdde6f23b36d3c5ee52ad56b73bcef81fa6547',
        'kernel.config': 'df20cf2fe942720a29382c04a79b8068a1aa0e6dbaeb93ab8b5e57f586be42e4',
        'initramfs.cpio.gz': '2f85d138ea5269db5e7a7a74f275902783c774b149cf8d3d14d9da322d3b1e7f',
    }
    for name, digest in expected.items():
        assert sha(base / name) == digest, name
    assert 'CONFIG_COMPAT_32BIT_TIME=y' in (base / 'kernel.config').read_text()
    out = args.output.resolve()
    ui_bin = args.ui_bin.resolve()
    assert ui_bin.is_file()
    out.mkdir(parents=True, exist_ok=False)
    bins = out / 'overlay/usr/bin'
    bins.mkdir(parents=True)
    sources = [source / 'dab-diagnostic.c', ui / 'src/platform/tuner/t4b_uart.c',
               ui / 'src/services/protocols/t4b_transaction.c', ui / 'src/services/protocols/t4b_frame.c']
    subprocess.run(['arm-linux-gnueabihf-gcc', '-std=c11', '-O2', '-Wall', '-Wextra',
                    '-Werror', '-static', '-I', str(ui), *map(str, sources),
                    '-o', str(bins / 'dab-diagnostic')], check=True)
    subprocess.run(['arm-linux-gnueabihf-strip', str(bins / 'dab-diagnostic')], check=True)
    subprocess.run(['arm-linux-gnueabihf-gcc', '-std=c11', '-O2', '-Wall', '-Wextra',
                    '-Werror', '-static', str(source / 'dab-fifo.c'), '-o', str(bins / 'dab-fifo')], check=True)
    subprocess.run(['arm-linux-gnueabihf-strip', str(bins / 'dab-fifo')], check=True)
    shutil.copyfile(source / 'dab-test.sh', bins / 'dab-test.sh')
    shutil.copyfile(source / 'dab-audio-test.sh', bins / 'dab-audio-test.sh')
    shutil.copyfile(source / 'dab-ui-test.sh', bins / 'dab-ui-test.sh')
    shutil.copyfile(ui_bin, bins / 'radio4g-ui')
    subprocess.run(['sh', '-n', str(bins / 'dab-test.sh')], check=True)
    subprocess.run(['sh', '-n', str(bins / 'dab-audio-test.sh')], check=True)
    subprocess.run(['sh', '-n', str(bins / 'dab-ui-test.sh')], check=True)
    spec = importlib.util.spec_from_file_location('package', ui / 'packaging/package-persistent.py')
    package = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(package)
    before = package.entries(base / 'initramfs.cpio.gz')
    init = before['init'][1].decode()
    boot = 'radio4g-boot || echo "U28A_BOOT_FAILED: recovery console available"'
    assert init.count(boot) == 1
    init = init.replace(boot, 'echo "DAB RAM diagnostic: storage and UI autostart disabled; run dab-test.sh manually"')
    (out / 'overlay/init').write_text(init)
    subprocess.run([sys.executable, str(source.parent / 'common/repack-initramfs.py'),
                    '--base', str(base / 'initramfs.cpio.gz'), '--payload-dir', str(out / 'overlay'),
                    '--output', str(out / 'system')], check=True)
    after = package.entries(out / 'system/initramfs.cpio.gz')
    changed = [name for name in before if before[name] != after.get(name)]
    assert changed == ['init', 'usr/bin/radio4g-ui'], changed
    for name in ('zImage', 'board.dtb', 'kernel.config'):
        assert sha(out / 'system' / name) == expected[name]
    dts = subprocess.check_output(['dtc', '-I', 'dtb', '-O', 'dts', str(base / 'board.dtb')],
                                  stderr=subprocess.DEVNULL, text=True)
    import re
    uart = re.search(r'serial@21f4000\s*\{([^}]+)', dts).group(1)
    assert 'dmas' not in uart and 'dma-names' not in uart and '"okay"' in uart
    manifest = json.loads((out / 'system/manifest.json').read_text())
    boot_lines = ['setenv bootargs console=ttymxc3,115200n8 earlycon rdinit=/init']
    for name, address in [('zImage', '0x12000000'), ('initramfs.cpio.gz', '0x12c00000'), ('board.dtb', '0x18000000')]:
        m = manifest[name]
        boot_lines += [f'# Transfer {name} with YMODEM at {address}; verify CRC {m["uboot_crc32"]}',
                       f'loady {address}', f'crc32 {address} {m["boot_size"]}']
    assert 0x12c00000 + manifest['initramfs.cpio.gz']['bytes'] < 0x18000000
    boot_lines += [f'bootz 0x12000000 0x12c00000:{manifest["initramfs.cpio.gz"]["boot_size"]} 0x18000000']
    (out / 'BOOT-RAM.txt').write_text('\n'.join(boot_lines) + '\n')
    report = {'baseline': expected, 'ui_binary_sha256': sha(ui_bin), 'changed_entries': changed,
              'added_entries': sorted(set(after) - set(before)), 'preserved_entries': len(before)-1,
              'installed': False, 'live_validated': False, 'uart5_pio': True,
              'source_sha256': {str(p.relative_to(repo)): sha(p) for p in sources +
                               [ui / 'src/platform/tuner/t4b_uart.h', ui / 'src/services/protocols/t4b_transaction.h',
                                ui / 'src/services/protocols/t4b_frame.h', source / 'dab-test.sh', source / 'dab-fifo.c',
                                source / 'dab-audio-test.sh', source / 'dab-ui-test.sh',
                                ui / 'src/platform/tuner/dab_catalog.c', ui / 'src/platform/tuner/dab_catalog.h',
                                ui / 'src/platform/linux_main.c', ui / 'src/platform/audio/linux_audio.c',
                                ui / 'src/platform/tuner/fm_linux.c', ui / 'src/services/radio/fm_sequence.c',
                                ui / 'src/ui/view.c', ui / 'src/core/player/player.c', ui / 'CMakeLists.txt',
                                source / 'test-diagnostic.py', source / 'test-harness.py', source / 'test-fifo.py',
                                source.parent / 'common/repack-initramfs.py', Path(__file__).resolve()]}}
    (out / 'verification.json').write_text(json.dumps(report, indent=2) + '\n')
    (out / 'SHA256SUMS').write_text(''.join(f'{sha(p)}  {p.relative_to(out).as_posix()}\n'
        for p in sorted(out.rglob('*')) if p.is_file() and p.name != 'SHA256SUMS'))
    print(json.dumps(report, indent=2))

if __name__ == '__main__':
    main()
