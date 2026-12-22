"""Build a coordinated p4 data candidate offline. Never access target storage."""
import argparse
import hashlib
import importlib.util
import json
from pathlib import Path
import stat
import zlib


def load(name, path):
    spec = importlib.util.spec_from_file_location(name, path)
    module = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(module)
    return module


def digest(path):
    return hashlib.sha256(path.read_bytes()).hexdigest()


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--app-build', type=Path, required=True)
    parser.add_argument('--output', type=Path, required=True)
    parser.add_argument('--previous-bundle', type=Path,
                        help='Already active p4 bundle whose boot trio will be exchanged')
    args = parser.parse_args()
    source = Path(__file__).resolve().parents[1]
    repo = source.parent
    base = repo / 'firmware/ui-prototype/camera-r16-complete/bundle/c2'
    kernel = repo / 'firmware/ui-prototype/microphone-r4-kernel/zImage'
    previous_id = None
    if args.previous_bundle is not None:
        previous = json.loads((args.previous_bundle / 'preservation.json').read_text())
        previous_id = previous['bundle_id']
        assert previous_id.startswith('p4-') and len(previous_id) == 19
        assert args.previous_bundle.name.startswith('p4-candidate-offline-')
        assert previous['kernel_sha256'] == digest(args.previous_bundle / 'system/zImage')
    assert digest(kernel) == 'eb11745e6b52d87773d2589e029b608a4ad1c133dd9f6ba0a34200facb8773bb'
    manifest = json.loads((base / 'manifest.json').read_text())
    for name, record in manifest.items():
        assert digest(base / name) == record['sha256'], name
    cpio = load('cpio', source / 'packaging/package-persistent.py')
    mic = load('mic_package', source / 'components/microphone/package.py')
    before = cpio.entries(base / 'initramfs.cpio.gz')
    entries = dict(before)

    def put(name, path):
        entries[name] = (stat.S_IFREG | 0o755, path.read_bytes(), 0, 0)

    for program in ('radio4g-ui', 'radio4g-camera', 'radio4g-microphone'):
        put('usr/bin/' + program, args.app_build / program)
    put('usr/bin/radio4g-camera-hardware', source / 'components/camera/hardware.sh')
    for origin, target in [('app.sh', 'radio4g-app'), ('media-mount.sh', 'radio4g-media-mount'),
                           ('inventory-p4.sh', 'radio4g-inventory-p4')]:
        put('usr/bin/' + target, source / 'packaging/persistent' / origin)
    put('usr/bin/radio4g-camera-service', source / 'components/camera/service.sh')
    # A dedicated bundle path keeps the prior boot trio and app untouched.
    identity = hashlib.sha256(kernel.read_bytes() + (base / 'board.dtb').read_bytes())
    for name, entry in sorted(entries.items()):
        identity.update(name.encode() + b'\0' + entry[1])
    bundle_id = 'p4-' + identity.hexdigest()[:16]
    boot = (source / 'packaging/persistent/boot.sh').read_text()
    assert boot.count('radio4g-app start') == 1
    boot = boot.replace('radio4g-app start',
                        f"printf '%s\\n' /persist/bundles/{bundle_id}/app > /run/radio4g-app-root\nradio4g-app start")
    entries['usr/bin/radio4g-boot'] = (stat.S_IFREG | 0o755, boot.encode(), 0, 0)
    assert entries['init'] == before['init']
    args.output.mkdir(parents=True, exist_ok=False)
    system = args.output / 'system'
    system.mkdir()
    (system / 'initramfs.cpio.gz').write_bytes(mic.archive(entries))
    (system / 'zImage').write_bytes(kernel.read_bytes())
    (system / 'board.dtb').write_bytes((base / 'board.dtb').read_bytes())
    (system / 'kernel.config').write_bytes((base / 'kernel.config').read_bytes())
    app = args.output / 'app'
    app.mkdir()
    ui = args.app_build / 'radio4g-ui'
    (app / 'radio4g-ui').write_bytes(ui.read_bytes())
    apphash = digest(ui)
    (app / 'SHA256SUMS').write_text(f'{apphash}  radio4g-ui\n')
    (args.output / 'boot-exchange').write_bytes((args.app_build / 'boot-exchange').read_bytes())
    after = cpio.entries(system / 'initramfs.cpio.gz')
    changed = sorted(name for name in before if before[name] != after.get(name))
    assert set(changed) <= {'usr/bin/radio4g-app', 'usr/bin/radio4g-boot',
                            'usr/bin/radio4g-camera', 'usr/bin/radio4g-camera-service',
                            'usr/bin/radio4g-camera-hardware',
                            'usr/bin/radio4g-ui'}, changed
    assert {'usr/bin/radio4g-app', 'usr/bin/radio4g-boot', 'usr/bin/radio4g-camera',
            'usr/bin/radio4g-ui'} <= set(changed)
    assert (system / 'board.dtb').read_bytes() == (base / 'board.dtb').read_bytes()
    assert b'CONFIG_COMPAT_32BIT_TIME=y' in (system / 'kernel.config').read_bytes()
    report = {'bundle_id': bundle_id, 'baseline': str(base.relative_to(repo)),
              'changed': changed, 'added': sorted(after.keys() - before.keys()),
              'kernel_sha256': digest(kernel), 'app_sha256': apphash,
              'live_validated': False, 'p4_writes_authorized': False,
              'external_camera_backup_verified': False,
              'previous_boot': '/boot/u27-2f85d138ea52',
              'previous_app': '/persist/app' if previous_id is None else
              f'/persist/bundles/{previous_id}/app'}
    (args.output / 'preservation.json').write_text(json.dumps(report, indent=2) + '\n')
    stage = f'''#!/bin/sh
# Manual post-approval staging on identified p10. Does not select boot or write p4.
set -eu
source=${{1:?verified bundle directory under /tmp required}}
case "$source" in /tmp/*) ;; *) exit 2;; esac
[ "$(cat /sys/class/block/mmcblk2/device/cid)" = 150100384753443452137c5b58e83400 ]
[ "$(cat /sys/class/block/mmcblk2p10/start)" = 3272704 ]
[ "$(cat /sys/class/block/mmcblk2p10/size)" = 716800 ]
[ "$(cat /sys/class/block/mmcblk2p4/start)" = 3997696 ]
[ "$(cat /sys/class/block/mmcblk2p4/size)" = 10883072 ]
blkid /dev/mmcblk2p10 | grep -Fq 'UUID="0d52e73e-cf1f-43d0-a574-ae29aab6fb90"'
blkid /dev/mmcblk2p4 | grep -Fq 'UUID="2050957e-f703-4505-9f4c-41047bf8f2c6"'
grep -q '^/dev/mmcblk2p10 /persist ext4 ro,' /proc/mounts
grep -q '^/dev/mmcblk2p4 /data ext4 ro,' /proc/mounts
[ "$(cat /persist/radio4g-layout)" = radio4g-u28a-v1 ]
[ -d /data/radio4g/v1/camera ]
[ "$(find /data/radio4g/v1/camera -mindepth 1 -maxdepth 1 -type d | wc -l)" -ge 26 ]
[ ! -e /persist/bundles/{bundle_id} ]
[ ! -L /persist/bundles/{bundle_id} ]
[ ! -e /persist/bundles/.{bundle_id}.staging ]
[ ! -L /persist/bundles/.{bundle_id}.staging ]
need_kib=$(du -sk "$source/system" "$source/app" | awk '{{total+=$1}} END {{print total+16384}}')
[ "$(df -k /persist | tail -1 | awk '{{print $4}}')" -gt "$need_kib" ]
'''
    if previous_id is not None:
        for name in ('zImage', 'board.dtb', 'initramfs.cpio.gz'):
            stage += (f"echo '{digest(args.previous_bundle / 'system' / name)}  "
                      f"/persist/boot/u27-2f85d138ea52/{name}' | sha256sum -c -\n")
        stage += (f"[ -d /persist/bundles/{previous_id}/app ]\n"
                  f"[ \"$(cat /run/radio4g-app-root)\" = /persist/bundles/{previous_id}/app ]\n")
    for name in ('zImage', 'board.dtb', 'initramfs.cpio.gz'):
        stage += f'echo "{digest(system / name)}  $source/system/{name}" | sha256sum -c -\n'
    stage += f'echo "{apphash}  $source/app/radio4g-ui" | sha256sum -c -\n'
    stage += f'''radio4g-app stop
mount -o remount,rw /persist
finish() {{ sync; mount -o remount,ro /persist; }}
trap finish EXIT
trap 'exit 1' HUP INT TERM
dest=/persist/bundles/.{bundle_id}.staging
mkdir -p "$dest/boot" "$dest/app/releases/{apphash}"
for name in zImage board.dtb initramfs.cpio.gz; do cp "$source/system/$name" "$dest/boot/$name"; done
cp "$source/app/radio4g-ui" "$dest/app/releases/{apphash}/radio4g-ui"
chmod 755 "$dest/app/releases/{apphash}/radio4g-ui"
cp "$source/app/SHA256SUMS" "$dest/app/releases/{apphash}/SHA256SUMS"
ln -s releases/{apphash} "$dest/app/current"
ln -s releases/{apphash} "$dest/app/previous"
catalog=/persist/app/dab-catalog.tsv
'''
    if previous_id is not None:
        stage += f'catalog=/persist/bundles/{previous_id}/app/dab-catalog.tsv\n'
    stage += f'''if [ -r "$catalog" ]; then
    cp "$catalog" "$dest/app/dab-catalog.tsv"
    cmp "$catalog" "$dest/app/dab-catalog.tsv"
fi
'''
    for name in ('zImage', 'board.dtb', 'initramfs.cpio.gz'):
        stage += f'echo "{digest(system / name)}  $dest/boot/{name}" | sha256sum -c -\n'
    stage += f'''echo "{apphash}  $dest/app/releases/{apphash}/radio4g-ui" | sha256sum -c -
sync
mv -T "$dest" /persist/bundles/{bundle_id}
finish
trap - EXIT HUP INT TERM
'''
    for name in ('zImage', 'board.dtb', 'initramfs.cpio.gz'):
        stage += f"echo '{digest(system / name)}  /persist/bundles/{bundle_id}/boot/{name}' | sha256sum -c -\n"
    stage += f"echo '{apphash}  /persist/bundles/{bundle_id}/app/releases/{apphash}/radio4g-ui' | sha256sum -c -\n"
    stage += "grep -q '^/dev/mmcblk2p10 /persist ext4 ro,' /proc/mounts\n"
    (args.output / 'stage-p10.sh').write_text(stage)
    exchange_hash = digest(args.output / 'boot-exchange')
    old = {'zImage': 'e5476c7bb34261ea1286e6dc144d155e40de0ac3e4d5a9dd97b50dc643e58d92',
           'initramfs.cpio.gz': '2f85d138ea5269db5e7a7a74f275902783c774b149cf8d3d14d9da322d3b1e7f',
           'board.dtb': '196dcfd22012946839b132e701fdde6f23b36d3c5ee52ad56b73bcef81fa6547'}
    if args.previous_bundle is not None:
        assert args.previous_bundle.name.startswith('p4-')
        old = {name: digest(args.previous_bundle / 'system' / name) for name in old}
    active = '/persist/boot/u27-2f85d138ea52'
    candidate = f'/persist/bundles/{bundle_id}/boot'
    for action in ('activate', 'rollback'):
        expected_active = old if action == 'activate' else {name: digest(system / name) for name in old}
        expected_other = {name: digest(system / name) for name in old} if action == 'activate' else old
        script = f'''#!/bin/sh
# Manual {action} after approval. First confirm U-Boot radio4g_path points at /boot/u27-2f85d138ea52.
set -eu
source=${{1:?verified candidate bundle in /tmp required}}
case "$source" in /tmp/*) ;; *) exit 2;; esac
[ "$(cat /sys/class/block/mmcblk2/device/cid)" = 150100384753443452137c5b58e83400 ]
[ "$(cat /sys/class/block/mmcblk2p10/start)" = 3272704 ]
[ "$(cat /sys/class/block/mmcblk2p10/size)" = 716800 ]
blkid /dev/mmcblk2p10 | grep -Fq 'UUID="0d52e73e-cf1f-43d0-a574-ae29aab6fb90"'
grep -q '^/dev/mmcblk2p10 /persist ext4 ro,' /proc/mounts
echo "{exchange_hash}  $source/boot-exchange" | sha256sum -c -
'''
        if action == 'rollback' and args.previous_bundle is None:
            script += '''# The old app cannot display new p4 photos. Export and verify them first.
grep -q '^/dev/mmcblk2p4 /data ext4 ro,' /proc/mounts
count=$(find /data/radio4g/v1/camera -mindepth 1 -maxdepth 1 -type d | wc -l)
[ "$count" -le 26 ] || [ -f /tmp/p4-new-camera-export.verified ] || {
    echo 'Export and verify new p4 photos before rollback' >&2; exit 1;
}
'''
        for name in old:
            script += f"echo '{expected_active[name]}  {active}/{name}' | sha256sum -c -\n"
            script += f"echo '{expected_other[name]}  {candidate}/{name}' | sha256sum -c -\n"
        script += f'''radio4g-app stop
mount -o remount,rw /persist
finish() {{ sync; mount -o remount,ro /persist; }}
trap finish EXIT
trap 'exit 1' HUP INT TERM
"$source/boot-exchange" {active} {candidate}
finish
trap - EXIT HUP INT TERM
grep -q '^/dev/mmcblk2p10 /persist ext4 ro,' /proc/mounts
echo 'RADIO4G_P4_BOOT_{action.upper()}_SYNCED'
'''
        (args.output / f'{action}-p10.sh').write_text(script)
    (args.output / 'migrate-p4.sh').write_bytes((source / 'packaging/persistent/migrate-p4.sh').read_bytes())
    (args.output / 'inventory-p4.sh').write_bytes((source / 'packaging/persistent/inventory-p4.sh').read_bytes())
    (args.output / 'export-p4-camera.sh').write_bytes((source / 'packaging/persistent/export-p4-camera.sh').read_bytes())
    files = sorted(p for p in args.output.rglob('*') if p.is_file())
    (args.output / 'SHA256SUMS').write_text(''.join(
        f'{digest(p)}  {p.relative_to(args.output).as_posix()}\n' for p in files))
    print(json.dumps(report, indent=2))


if __name__ == '__main__':
    main()
