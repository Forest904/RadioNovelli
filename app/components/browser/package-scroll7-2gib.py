"""Derive a new-layout scroll7 bundle without changing the preserved original.

Offline packaging only. The installed bridge is the rollback on this layout.
"""
import argparse
import hashlib
import importlib.util
import json
from pathlib import Path
import re
import zlib

SOURCE = Path(__file__).resolve().parents[2]
REPO = SOURCE.parent
ORIGINAL = REPO / 'firmware/ui-prototype/v1-browser-r8-scroll7'
BRIDGE = REPO / 'firmware/ui-prototype/storage-maintenance/bridge-bundle-v3'
RUNTIME_HASH = '7687a1f2906e2cd5d638703323d70b24db733d302b8ebb6a5a511d5bbf5d9f56'
BRIDGE_ID = 'p4-497eb99b5e6c3249'
ACTIVE_BOOT = '/bundles/p4-e49c0872ee18733a/boot'
OLD = {'716800': '4194304', '3997696': '7475200',
       '10883072': '7405568', 'radio4g-u28a-v1': 'radio4g-u28a-v2-2gib'}


def sha(data):
    return hashlib.sha256(data).hexdigest()


def load(name, path):
    spec = importlib.util.spec_from_file_location(name, path)
    module = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(module)
    return module


def replace_once(data, old, new, label):
    old, new = old.encode(), new.encode()
    if data.count(old) != 1:
        raise ValueError(f'{label}: expected one {old!r}, found {data.count(old)}')
    return data.replace(old, new)


def layout(data, label):
    for old, new in OLD.items():
        if old.encode() in data:
            data = data.replace(old.encode(), new.encode())
    if any(old.encode() in data for old in OLD):
        raise ValueError(f'{label}: old layout remains')
    return data


def check_manifest(root):
    for line in (root / 'SHA256SUMS').read_text().splitlines():
        digest, name = line.split('  ', 1)
        if sha((root / name).read_bytes()) != digest:
            raise ValueError(f'{root}: mismatch {name}')


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--build', type=Path, required=True)
    parser.add_argument('--repro', type=Path, required=True)
    parser.add_argument('--output', type=Path, required=True)
    args = parser.parse_args()
    if args.output.exists():
        raise ValueError('Output already exists; original and prior variants are immutable')
    check_manifest(ORIGINAL)
    check_manifest(BRIDGE)
    profile = {'layout': 'proposed-2gib', 'p10_start': 3272704,
               'p10_sectors': 4194304, 'p4_start': 7475200, 'p4_sectors': 7405568}
    identity = {'cid': '150100384753443452137d1358903400',
                'p4_uuid': '436b6660-170a-4ad0-b345-cf950b83b59f'}
    for build in (args.build, args.repro):
        if json.loads((build / 'storage-layout.json').read_text()) != profile:
            raise ValueError('Build layout mismatch')
        if json.loads((build / 'device-identity.json').read_text()) != identity:
            raise ValueError('Build identity mismatch')
    programs = ('radio4g-ui', 'radio4g-camera', 'radio4g-microphone')
    for program in programs:
        if (args.build / program).read_bytes() != (args.repro / program).read_bytes():
            raise ValueError(f'Non-reproducible ARM program: {program}')
    cpio = load('scroll7_2gib_cpio', SOURCE / 'packaging/package-persistent.py')
    pack = load('scroll7_2gib_pack', SOURCE / 'components/microphone/package.py')
    tar = load('scroll7_2gib_tar', SOURCE / 'packaging/package-v1.py')
    before = cpio.entries(ORIGINAL / 'system/initramfs.cpio.gz')
    entries = dict(before)
    for program in programs:
        name = 'usr/bin/' + program
        mode, _, uid, gid = before[name]
        binary = (args.build / program).read_bytes()
        if binary[:4] != b'\x7fELF' or binary[18:20] != b'\x28\0':
            raise ValueError(f'{program}: expected ARM ELF')
        for value in (identity['cid'], '4194304', '7475200', '7405568',
                      'radio4g-u28a-v2-2gib'):
            if value.encode() not in binary:
                raise ValueError(f'{program}: missing {value}')
        if bytes.fromhex(identity['p4_uuid'].replace('-', '')) not in binary:
            raise ValueError(f'{program}: missing binary p4 UUID')
        entries[name] = (mode, binary, uid, gid)
    scripts = ('radio4g-boot', 'radio4g-install', 'radio4g-media-mount',
               'radio4g-inventory-p4', 'radio4g-v1-check')
    for script in scripts:
        name = 'usr/bin/' + script
        mode, data, uid, gid = entries[name]
        entries[name] = (mode, layout(data, name), uid, gid)
    name = 'usr/bin/radio4g-boot'
    mode, boot, uid, gid = entries[name]
    anchor = b'mkdir -p /persist\nmount -t ext4'
    guard = (b'[ "$device" = /dev/mmcblk2p10 ]\n'
             b'[ "$uuid" = 0d52e73e-cf1f-43d0-a574-ae29aab6fb90 ]\n'
             b'[ "$(cat /sys/class/block/mmcblk2/device/cid)" = 150100384753443452137d1358903400 ]\n'
             b'[ "$(cat /sys/class/block/mmcblk2p10/start)" = 3272704 ]\n'
             b'[ "$(cat /sys/class/block/mmcblk2p10/size)" = 4194304 ]\n'
             b'[ "$(cat /sys/class/block/mmcblk2p4/start)" = 7475200 ]\n'
             b'[ "$(cat /sys/class/block/mmcblk2p4/size)" = 7405568 ]\n'
             + anchor)
    boot = replace_once(boot, anchor.decode(), guard.decode(), name)
    digest = sha((ORIGINAL / 'system/initramfs.cpio.gz').read_bytes()
                 + b''.join(entries['usr/bin/' + p][1] for p in programs)
                 + b'radio4g-u28a-v2-2gib')
    bundle_id = 'p4-' + digest[:16]
    if bundle_id in (BRIDGE_ID, 'p4-e97ae35e89e71a16'):
        raise ValueError('Bundle ID collision')
    if boot.count(b'p4-e97ae35e89e71a16') != 2:
        raise ValueError('Unexpected browser boot roots')
    boot = boot.replace(b'p4-e97ae35e89e71a16', bundle_id.encode())
    entries[name] = (mode, boot, uid, gid)
    if entries['init'] != before['init'] or set(entries) != set(before):
        raise ValueError('Initramfs preservation failure')
    expected_changed = {'usr/bin/' + p for p in programs + scripts}
    changed = {name for name in entries if entries[name] != before[name]}
    if changed != expected_changed:
        raise ValueError(f'Unexpected initramfs changes: {changed ^ expected_changed}')
    files = {}
    for line in (ORIGINAL / 'SHA256SUMS').read_text().splitlines():
        _, name = line.split('  ', 1)
        files[name] = (ORIGINAL / name).read_bytes()
    files['system/initramfs.cpio.gz'] = pack.archive(entries)
    ui = entries['usr/bin/radio4g-ui'][1]
    files['app/radio4g-ui'] = ui
    files['app/SHA256SUMS'] = f'{sha(ui)}  radio4g-ui\n'.encode()
    files['check-v1.sh'] = layout(files['check-v1.sh'], 'check-v1.sh')
    target = json.loads(files['target.json'])
    target['previous_boot'] = ACTIVE_BOOT
    target['previous_app_sha256'] = sha((BRIDGE / 'app/radio4g-ui').read_bytes())
    target['previous_system'] = {name: sha((BRIDGE / 'system' / name).read_bytes())
                                 for name in ('zImage', 'board.dtb', 'initramfs.cpio.gz')}
    target['layout'] = profile
    target['marker'] = 'radio4g-u28a-v2-2gib'
    target['rollback_bundle'] = BRIDGE_ID
    files['target.json'] = (json.dumps(target, indent=2, sort_keys=True) + '\n').encode()
    stage = files['stage-p10.sh']
    stage = layout(stage, 'stage-p10.sh')
    for old, new in [('p4-e97ae35e89e71a16', bundle_id),
                     ('297e55fc6f90a0a54d35d0c7e42a8881dfb8a0b6ccb59b4b28a1f20d91393ee0', target['previous_app_sha256']),
                     ('0ee67f251c887ac6896389acbf6649847d275dd83b21d82728a3c2043ee911ce', target['previous_system']['initramfs.cpio.gz']),
                     ('baaad729d53cadf6b1831174b1d39f3b16910f281f67cad1934e8bea053f2260', sha(files['system/initramfs.cpio.gz'])),
                     ('095318f99b99490c51e8f00b8843480dfe820e674a2fa90696ecfe2b6bde961e', sha(ui)),
                     ('p4-e49c0872ee18733a/boot', 'p4-e49c0872ee18733a/boot')]:
        if old != new and old.encode() not in stage:
            raise ValueError(f'Staging missing {old}')
        stage = stage.replace(old.encode(), new.encode())
    # The active boot remains in the saved U-Boot path; the bridge app is elsewhere.
    stage = replace_once(stage, 'oldroot=/persist/app',
                         f'oldroot=/persist/bundles/{BRIDGE_ID}/app', 'stage predecessor')
    files['stage-p10.sh'] = stage
    exchange_hash = sha((BRIDGE / 'boot-exchange').read_bytes())
    switch = f'''#!/bin/sh
# Switch only the two identified boot directories; never changes U-Boot env.
set -eu
source=${{1:?verified bundle in /tmp required}}
phase=${{2:?activate or rollback required}}
case "$source" in /tmp/*) ;; *) exit 2;; esac
case "$phase" in activate|rollback) ;; *) exit 2;; esac
[ ! -L "$source" ]
[ "$(cat /sys/class/block/mmcblk2/device/cid)" = {identity['cid']} ]
[ "$(cat /sys/class/block/mmcblk2p10/start)" = 3272704 ]
[ "$(cat /sys/class/block/mmcblk2p10/size)" = 4194304 ]
[ "$(cat /sys/class/block/mmcblk2p4/start)" = 7475200 ]
[ "$(cat /sys/class/block/mmcblk2p4/size)" = 7405568 ]
blkid /dev/mmcblk2p10 | grep -Fq 'UUID="0d52e73e-cf1f-43d0-a574-ae29aab6fb90"'
blkid /dev/mmcblk2p4 | grep -Fq 'UUID="{identity['p4_uuid']}"'
[ "$(cat /persist/radio4g-layout)" = radio4g-u28a-v2-2gib ]
grep -q '^/dev/mmcblk2p10 /persist ext4 ro,' /proc/mounts
grep -q '^/dev/mmcblk2p4 /data ext4 ro,' /proc/mounts
[ "$(cat /proc/sys/kernel/tainted)" = 0 ]
(cd "$source" && sha256sum -c SHA256SUMS)
echo '{exchange_hash}  '$source'/boot-exchange' | sha256sum -c -
active=/persist{ACTIVE_BOOT}
candidate=/persist/bundles/{bundle_id}/boot
[ ! -L "$active" ] && [ ! -L "$candidate" ]
if [ "$phase" = activate ]; then
  active_hash={target['previous_system']['initramfs.cpio.gz']}
  candidate_hash={sha(files['system/initramfs.cpio.gz'])}
else
  active_hash={sha(files['system/initramfs.cpio.gz'])}
  candidate_hash={target['previous_system']['initramfs.cpio.gz']}
fi
echo "$active_hash  $active/initramfs.cpio.gz" | sha256sum -c -
echo "$candidate_hash  $candidate/initramfs.cpio.gz" | sha256sum -c -
radio4g-app stop
[ "$(cat /proc/sys/kernel/tainted)" = 0 ]
chmod 755 "$source/boot-exchange"
mount -o remount,rw /persist
finish() {{ sync; mount -o remount,ro /persist; }}
trap finish EXIT
trap 'exit 1' HUP INT TERM
"$source/boot-exchange" "$active" "$candidate"
finish
trap - EXIT HUP INT TERM
echo "$candidate_hash  $active/initramfs.cpio.gz" | sha256sum -c -
echo "$active_hash  $candidate/initramfs.cpio.gz" | sha256sum -c -
grep -q '^/dev/mmcblk2p10 /persist ext4 ro,' /proc/mounts
grep -q '^/dev/mmcblk2p4 /data ext4 ro,' /proc/mounts
echo "SCROLL7_2GIB_BOOT_SWITCH_SYNCED phase=$phase"
'''
    files['switch-boot.sh'] = switch.encode()
    files['boot-temporary.txt'] = f'setenv radio4g_path /bundles/{bundle_id}/boot\nrun bootcmd_radio4g\n'.encode()
    files['boot-rollback.txt'] = f'setenv radio4g_path {ACTIVE_BOOT}\nrun bootcmd_radio4g\n'.encode()
    files['boot-exchange'] = (BRIDGE / 'boot-exchange').read_bytes()
    files['persistent-gates.txt'] = f'''OFFLINE PLAN; no live write follows merely from this file.
Rollback on the new geometry is the installed bridge {BRIDGE_ID}.
No external p4/p10 backup exists. Keep both POR test files and old bundles.

Read-only preflight: serial capture, saved U-Boot path, CID, p10/p4 start/size,
UUID, marker, RO mounts, tainted=0, active boot/app hashes, runtime SHA, df.
Actual p10 free KiB must exceed du -sk(system, app, browser) + 16384 KiB.
Transfer payload to /tmp at Linux 460800 baud; compare transfer SHA on both ends.
Extract in /tmp, verify every SHA256SUMS entry and hard-link runtime source.
Ask user approval of the concrete transaction before the first eMMC write.

Stage: sh /tmp/scroll7-2gib/stage-p10.sh /tmp/scroll7-2gib
It stops UI, writes only a new p10 bundle, syncs and returns p10 RO.
Verify hashes, mount RO, tainted=0. Stop on any mismatch.
Switch boot only after reviewing the stage:
sh /tmp/scroll7-2gib/switch-boot.sh /tmp/scroll7-2gib activate
This exchanges boot directories; saved U-Boot path remains {ACTIVE_BOOT}.
Sync, RO, safe shutdown, then POR with capture already running.
For rollback on this geometry, run the same script with rollback, then POR.
If Linux cannot boot, use independent RAM rescue to inspect and restore the
bridge boot directory. No saveenv, p6 write, partition edit or ClearDB.
''' .encode()
    report = json.loads(files['preservation.json'])
    report.update(bundle_id=bundle_id, installed_rollback=ACTIVE_BOOT,
                  rollback_bundle=BRIDGE_ID, identity=identity, layout=profile,
                  changed_entries=sorted(changed), live_validated=False,
                  app_sha256=sha(ui), runtime_sha256=RUNTIME_HASH,
                  status='OFFLINE_NEW_GEOMETRY_NOT_LIVE_QUALIFIED')
    report['p10_budget'] = {'current_free_space_verified': False,
                            'minimum_free_kib_before_stage': 16 * 1024,
                            'runtime_reuse_bytes': 194609152,
                            'qualification': 'live df and script gate required before remount'}
    files['preservation.json'] = (json.dumps(report, indent=2, sort_keys=True) + '\n').encode()
    # Historical source archive remains byte-identical; build profile is recorded separately.
    files['build-profile.json'] = (json.dumps({'source_bundle': 'p4-e97ae35e89e71a16',
        'source_bundle_initramfs_sha256': sha((ORIGINAL / 'system/initramfs.cpio.gz').read_bytes()),
        'profile': profile, 'identity': identity, 'arm_program_sha256':
        {p: sha(entries['usr/bin/' + p][1]) for p in programs}}, indent=2, sort_keys=True) + '\n').encode()
    files['recovery-ram.txt'] = ('Serial capture before POR; 115200 8N1 in U-Boot. No saveenv.\n'
        'The independent maintenance rescue is documented in docs/research/linux-6.18/application.md; do not substitute this browser initramfs.\n'
        'For a temporary candidate boot use boot-temporary.txt; rollback uses boot-rollback.txt.\n').encode()
    files['SHA256SUMS'] = ''.join(f'{sha(data)}  {name}\n' for name, data in sorted(files.items())).encode()
    args.output.mkdir(parents=True)
    for name, data in files.items():
        path = args.output / name
        path.parent.mkdir(parents=True, exist_ok=True)
        path.write_bytes(data)
    payload = tar.tar_bytes(files)
    (args.output / 'payload.tar.gz').write_bytes(payload)
    (args.output / 'TRANSFER-SHA256SUMS').write_text(f'{sha(payload)}  payload.tar.gz\n')
    check_manifest(args.output)
    print(json.dumps({'bundle_id': bundle_id, 'payload_bytes': len(payload),
                      'payload_sha256': sha(payload), 'initramfs_sha256': sha(files['system/initramfs.cpio.gz']),
                      'changed_entries': sorted(changed)}, indent=2))


if __name__ == '__main__':
    main()
