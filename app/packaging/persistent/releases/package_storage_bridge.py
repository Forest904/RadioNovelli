"""Build an identified storage-layout bridge from the preserved v15 bundle.

Only local files are read and the output directory must not exist. The bridge
does not claim peripheral qualification or install anything on the radio.
"""
import argparse
import hashlib
import importlib.util
import json
from pathlib import Path


OLD = {'cid': '150100384753443452137d1358903400',
       'p4_uuid': '436b6660-170a-4ad0-b345-cf950b83b59f',
       'p4_start': '3997696', 'p4_size': '10883072',
       'p10_size': '716800', 'marker': 'radio4g-u28a-v1'}
NEW = {'cid': '150100384753443452137d1358903400',
       'p4_uuid': '436b6660-170a-4ad0-b345-cf950b83b59f',
       'p4_start': '7475200', 'p4_size': '7405568',
       'p10_size': '4194304', 'marker': 'radio4g-u28a-v2-2gib'}


def sha(data):
    return hashlib.sha256(data).hexdigest()


def module(name, path):
    spec = importlib.util.spec_from_file_location(name, path)
    result = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(result)
    return result


def replace_exact(data, name, fields):
    text = data.decode()
    for field in fields:
        old, new = OLD[field], NEW[field]
        count = text.count(old)
        if count < 1:
            raise ValueError(f'{name}: missing {field} guard')
        text = text.replace(old, new)
    return text.encode()


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('baseline', type=Path)
    parser.add_argument('build', type=Path)
    parser.add_argument('output', type=Path)
    args = parser.parse_args()
    if args.output.exists():
        raise ValueError('Bridge output must be new')
    source = Path(__file__).resolve().parents[3]
    cpio = module('storage_bridge_cpio', source / 'packaging/package-persistent.py')
    pack = module('storage_bridge_pack', source / 'components/microphone/package.py')
    system = args.baseline / 'system'
    expected = {
        'zImage': 'eb11745e6b52d87773d2589e029b608a4ad1c133dd9f6ba0a34200facb8773bb',
        'board.dtb': 'a14368d05a50c91bac13af73a2b6962812b9aea29dbf5bed59e91b6f6764af78',
        'initramfs.cpio.gz': '0ee67f251c887ac6896389acbf6649847d275dd83b21d82728a3c2043ee911ce',
    }
    for name, digest in expected.items():
        if sha((system / name).read_bytes()) != digest:
            raise ValueError(f'Unexpected baseline {name}')
    before = cpio.entries(system / 'initramfs.cpio.gz')
    entries = dict(before)
    scripts = {
        'usr/bin/radio4g-boot': ('marker',),
        'usr/bin/radio4g-install': ('marker',),
        'usr/bin/radio4g-media-mount': ('cid', 'p4_uuid', 'p4_start', 'p4_size'),
        'usr/bin/radio4g-inventory-p4':
            ('cid', 'p4_uuid', 'p4_start', 'p4_size', 'p10_size'),
    }
    for name, fields in scripts.items():
        mode, content, uid, gid = before[name]
        entries[name] = (mode, replace_exact(content, name, fields), uid, gid)
    # The boot gate checks the physical identity before the first p10 mount.
    name = 'usr/bin/radio4g-boot'
    mode, content, uid, gid = entries[name]
    anchor = b'mkdir -p /persist\nmount -t ext4'
    guard = (b'[ "$uuid" = 0d52e73e-cf1f-43d0-a574-ae29aab6fb90 ]\n'
             + b'[ "$(cat /sys/class/block/mmcblk2/device/cid)" = '
             + NEW['cid'].encode() + b' ]\n'
             + b'[ "$(cat /sys/class/block/mmcblk2p10/start)" = 3272704 ]\n'
             + b'[ "$(cat /sys/class/block/mmcblk2p10/size)" = '
             + NEW['p10_size'].encode() + b' ]\n'
             + b'[ "$(cat /sys/class/block/mmcblk2p4/start)" = '
             + NEW['p4_start'].encode() + b' ]\n'
             + b'[ "$(cat /sys/class/block/mmcblk2p4/size)" = '
             + NEW['p4_size'].encode() + b' ]\n'
             + b'[ "$device" = /dev/mmcblk2p10 ]\n'
             + b'mkdir -p /persist\nmount -t ext4')
    if content.count(anchor) != 1:
        raise ValueError('Unexpected v15 boot script')
    entries[name] = (mode, content.replace(anchor, guard), uid, gid)
    # The retained installer is also bound to the same identified p10.
    name = 'usr/bin/radio4g-install'
    mode, content, uid, gid = entries[name]
    anchor = b'name=${device##*/}\n'
    fixed = (b'[ "$device" = /dev/mmcblk2p10 ]\n'
             + b'[ "$cid" = ' + NEW['cid'].encode() + b' ]\n'
             + b'[ "$start" = 3272704 ]\n'
             + b'[ "$size" = ' + NEW['p10_size'].encode() + b' ]\n'
             + b'[ "$uuid" = 0d52e73e-cf1f-43d0-a574-ae29aab6fb90 ]\n'
             + anchor)
    if content.count(anchor) != 1:
        raise ValueError('Unexpected v15 installer')
    entries[name] = (mode, content.replace(anchor, fixed), uid, gid)
    for program in ('radio4g-ui', 'radio4g-camera', 'radio4g-microphone'):
        path = args.build / program
        data = path.read_bytes()
        if data[:4] != b'\x7fELF' or data[18:20] != b'\x28\0':
            raise ValueError(f'{program} is not ARM ELF')
        for field in ('cid', 'p4_start', 'p4_size', 'p10_size', 'marker'):
            if NEW[field].encode() not in data:
                raise ValueError(f'{program}: missing new {field}')
        if bytes.fromhex('2050957ef70345059f4c41047bf8f2c6') in data:
            raise ValueError(f'{program}: old p4 binary UUID remains')
        if bytes.fromhex('436b6660170a4ad0b345cf950b83b59f') not in data:
            raise ValueError(f'{program}: new p4 binary UUID missing')
        name = 'usr/bin/' + program
        mode, _, uid, gid = before[name]
        entries[name] = (mode, data, uid, gid)
    if entries['init'] != before['init']:
        raise AssertionError('init changed')
    # Bind the identity to the complete candidate payload, including boot script.
    identity = hashlib.sha256()
    for name, record in sorted(entries.items()):
        identity.update(name.encode() + b'\0' + record[1])
    bundle_id = 'p4-' + identity.hexdigest()[:16]
    name = 'usr/bin/radio4g-boot'
    mode, content, uid, gid = entries[name]
    old_root = b'/persist/bundles/p4-e49c0872ee18733a/app'
    if content.count(old_root) != 1:
        raise ValueError('Unexpected v15 app root')
    entries[name] = (mode, content.replace(old_root,
                    f'/persist/bundles/{bundle_id}/app'.encode()), uid, gid)
    args.output.mkdir(parents=True)
    out_system = args.output / 'system'
    out_app = args.output / 'app'
    out_system.mkdir()
    out_app.mkdir()
    for name in ('zImage', 'board.dtb'):
        (out_system / name).write_bytes((system / name).read_bytes())
    (out_system / 'initramfs.cpio.gz').write_bytes(pack.archive(entries))
    app = (args.build / 'radio4g-ui').read_bytes()
    (out_app / 'radio4g-ui').write_bytes(app)
    (out_app / 'SHA256SUMS').write_text(sha(app) + '  radio4g-ui\n')
    exchange = source.parent / 'firmware/ui-prototype/p4-candidate-offline-v15/boot-exchange'
    exchange_bytes = exchange.read_bytes()
    if exchange_bytes[:4] != b'\x7fELF' or exchange_bytes[18:20] != b'\x28\0':
        raise ValueError('Boot exchange is not ARM ELF')
    (args.output / 'boot-exchange').write_bytes(exchange_bytes)
    after = cpio.entries(out_system / 'initramfs.cpio.gz')
    changed = sorted(name for name in before if before[name] != after.get(name))
    if changed != sorted(scripts | {f'usr/bin/{name}': () for name in
                                  ('radio4g-ui', 'radio4g-camera', 'radio4g-microphone')}):
        raise AssertionError(f'Unexpected changed entries: {changed}')
    if after.keys() != before.keys():
        raise AssertionError('Initramfs entry set changed')
    report = {'status': 'OFFLINE_STORAGE_BRIDGE_NOT_LIVE_QUALIFIED',
              'bundle_id': bundle_id, 'baseline': str(args.baseline),
              'source_commit': 'd5063b4', 'layout': 'proposed-2gib',
              'changed_entries': changed, 'app_sha256': sha(app),
              'boot_root': f'/persist/bundles/{bundle_id}/app',
              'files': {p.relative_to(args.output).as_posix(): sha(p.read_bytes())
                        for p in sorted(args.output.rglob('*')) if p.is_file()}}
    (args.output / 'manifest.json').write_text(json.dumps(report, indent=2) + '\n')
    (args.output / 'SHA256SUMS').write_text(''.join(
        f'{sha(p.read_bytes())}  {p.relative_to(args.output).as_posix()}\n'
        for p in sorted(args.output.rglob('*')) if p.is_file()))
    print(json.dumps(report, indent=2))


if __name__ == '__main__':
    main()
