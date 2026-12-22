"""Add audited static ext4 tools to the v15 RAM rescue image, without p10 writes."""
import argparse
import hashlib
import importlib.util
import json
from pathlib import Path
import stat


def load(name, path):
    spec = importlib.util.spec_from_file_location(name, path)
    module = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(module)
    return module


def sha(path):
    return hashlib.sha256(path.read_bytes()).hexdigest()


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('baseline', type=Path)
    parser.add_argument('tools', type=Path)
    parser.add_argument('output', type=Path)
    args = parser.parse_args()
    if args.output.exists():
        raise ValueError('Output must be new')
    source = Path(__file__).resolve().parents[3]
    cpio = load('maintenance_cpio', source / 'packaging/package-persistent.py')
    pack = load('maintenance_pack', source / 'components/microphone/package.py')
    system = args.baseline / 'system'
    original = system / 'initramfs.cpio.gz'
    if sha(original) != '0ee67f251c887ac6896389acbf6649847d275dd83b21d82728a3c2043ee911ce':
        raise ValueError('Unexpected installed v15 initramfs baseline')
    if sha(system / 'zImage') != 'eb11745e6b52d87773d2589e029b608a4ad1c133dd9f6ba0a34200facb8773bb':
        raise ValueError('Unexpected kernel baseline')
    if sha(system / 'board.dtb') != 'a14368d05a50c91bac13af73a2b6962812b9aea29dbf5bed59e91b6f6764af78':
        raise ValueError('Unexpected DTB baseline')
    before = cpio.entries(original)
    boot = before['usr/bin/radio4g-boot'][1]
    if b'[ -n "$uuid" ] || { echo \'U28A_RESCUE no persistent UUID requested\'; exit 0; }' not in boot:
        raise ValueError('No verified RAM-only boot gate')
    entries = dict(before)
    names = ('e2fsck', 'mke2fs', 'resize2fs', 'dumpe2fs')
    tool_hashes = {}
    for name in names:
        content = (args.tools / name).read_bytes()
        if content[:4] != b'\x7fELF' or content[18:20] != b'\x28\0':
            raise ValueError(f'{name} is not ARM ELF')
        entries['usr/bin/' + name] = (stat.S_IFREG | 0o755, content, 0, 0)
        tool_hashes[name] = hashlib.sha256(content).hexdigest()
    args.output.mkdir(parents=True)
    for name in ('zImage', 'board.dtb'):
        (args.output / name).write_bytes((system / name).read_bytes())
    (args.output / 'initramfs.cpio.gz').write_bytes(pack.archive(entries))
    after = cpio.entries(args.output / 'initramfs.cpio.gz')
    if any(after[name] != entry for name, entry in before.items()):
        raise AssertionError('Baseline initramfs entry modified')
    report = {'status': 'OFFLINE_RAM_MAINTENANCE_UNTESTED_ON_TARGET',
              'source': str(args.baseline), 'added_tools': tool_hashes,
              'kernel_sha256': sha(args.output / 'zImage'),
              'dtb_sha256': sha(args.output / 'board.dtb'),
              'initramfs_sha256': sha(args.output / 'initramfs.cpio.gz'),
              'bootargs': 'console=ttymxc3,115200n8 earlycon rdinit=/init',
              'no_radio4g_uuid': True}
    (args.output / 'manifest.json').write_text(json.dumps(report, indent=2) + '\n')
    print(json.dumps(report, indent=2))


if __name__ == '__main__':
    main()
