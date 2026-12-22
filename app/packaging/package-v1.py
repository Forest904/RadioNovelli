"""Reproducible integrated v1 candidate for an explicitly identified radio.

Offline only. Retain the validated v15 kernel/DTB and every unrelated entry.
Staging never selects boot, formats storage, or writes p4/p6.
"""
import argparse
import gzip
import hashlib
import importlib.util
import io
import json
from pathlib import Path
import re
import stat
import tarfile
import uuid
import zlib

SOURCE = Path(__file__).resolve().parents[1]
REPO = SOURCE.parent
OLD_CID = '150100384753443452137c5b58e83400'
OLD_UUID = '2050957e-f703-4505-9f4c-41047bf8f2c6'


def sha(data):
    return hashlib.sha256(data).hexdigest()


def load(name, path):
    spec = importlib.util.spec_from_file_location(name, path)
    module = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(module)
    return module


def tar_bytes(files):
    buffer = io.BytesIO()
    with tarfile.open(fileobj=buffer, mode='w', format=tarfile.USTAR_FORMAT) as archive:
        for name, data in sorted(files.items()):
            entry = tarfile.TarInfo(name)
            entry.size = len(data)
            entry.mode = 0o755 if name.endswith('.sh') else 0o644
            archive.addfile(entry, io.BytesIO(data))
    return gzip.compress(buffer.getvalue(), mtime=0)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--app-build', type=Path, required=True)
    parser.add_argument('--target', type=Path, required=True,
                        help='Local JSON: cid, p4_uuid, previous_boot, previous_app_sha256, previous_system hashes')
    parser.add_argument('--cellular-apks', type=Path, default=Path.home() / 'radionovelli-6.18/downloads/cellular/apks')
    parser.add_argument('--output', type=Path, required=True)
    parser.add_argument('--wifi-prefix', type=Path, help='Verified static r7 Wi-Fi install prefix')
    parser.add_argument('--predecessor', type=Path, help='Preserved r6 bundle for complete entry comparison')
    args = parser.parse_args()
    target = json.loads(args.target.read_text())
    assert re.fullmatch('[0-9a-f]{32}', target['cid'])
    assert str(uuid.UUID(target['p4_uuid'])) == target['p4_uuid']
    assert re.fullmatch(r'/bundles/p4-[0-9a-f]{16}/boot', target['previous_boot'])
    assert re.fullmatch('[0-9a-f]{64}', target['previous_app_sha256'])
    assert set(target['previous_system']) == {'zImage', 'board.dtb', 'initramfs.cpio.gz'}
    assert all(re.fullmatch('[0-9a-f]{64}', h) for h in target['previous_system'].values())
    identity = json.loads((args.app_build / 'device-identity.json').read_text())
    assert identity == {k: target[k] for k in ('cid', 'p4_uuid')}, 'Build/target mismatch'
    base = REPO / 'firmware/ui-prototype/p4-candidate-offline-v15'
    for line in (base / 'SHA256SUMS').read_text().splitlines():
        expected, name = line.split('  ', 1)
        assert sha((base / name).read_bytes()) == expected, name
    cpio = load('cpio_v1', SOURCE / 'packaging/package-persistent.py')
    pack = load('archive_v1', SOURCE / 'components/microphone/package.py')
    before = cpio.entries(base / 'system/initramfs.cpio.gz')
    entries = dict(before)
    changed = set()
    entries['etc/radio4g-device-identity'] = (stat.S_IFREG | 0o444,
        f"radio4g-device-v1 {target['cid']} {target['p4_uuid']}\n".encode(), 0, 0)

    def put(name, data):
        entries[name] = (stat.S_IFREG | 0o755, data, 0, 0)
        changed.add(name)

    for program in ('radio4g-ui', 'radio4g-camera', 'radio4g-microphone'):
        data = (args.app_build / program).read_bytes()
        assert data[:4] == b'\x7fELF' and data[18:20] == b'\x28\x00', program
        assert target['cid'].encode() in data and uuid.UUID(target['p4_uuid']).bytes in data, program
        if target['cid'] != OLD_CID:
            assert OLD_CID.encode() not in data, program
        if target['p4_uuid'] != OLD_UUID:
            assert uuid.UUID(OLD_UUID).bytes not in data, program
        put('usr/bin/' + program, data)
    preview = (args.app_build / 'radio4g-camera-preview').read_bytes()
    assert preview[:4] == b'\x7fELF' and preview[18:20] == b'\x28\x00', 'radio4g-camera-preview'
    put('usr/bin/radio4g-camera-preview', preview)
    for name, source in {
        'radio4g-app': 'packaging/persistent/app.sh',
        'radio4g-camera-hardware': 'components/camera/hardware.sh',
        'radio4g-camera-service': 'components/camera/service.sh',
        'radio4g-bluetooth': 'packaging/persistent/bluetooth-services.sh',
        'radio4g-data': 'packaging/persistent/data.sh',
        'radio4g-media-mount': 'packaging/persistent/media-mount.sh',
        'radio4g-inventory-p4': 'packaging/persistent/inventory-p4.sh',
        'radio4g-v1-check': 'packaging/persistent/check-v1.sh',
        'radio4g-debug': 'packaging/persistent/debug.sh',
    }.items():
        data = (SOURCE / source).read_text().replace(OLD_CID, target['cid']).replace(OLD_UUID, target['p4_uuid'])
        put('usr/bin/' + name, data.encode())
    # Add only pinned LTE userspace. Kernel/DTB and unrelated libraries stay intact.
    lte_archive = REPO / 'firmware/ram-test-6.18/artifacts-ram14-cellular-candidate/initramfs.cpio.gz'
    assert sha(lte_archive.read_bytes()) == '51130b5a591f0fcee3f3e6d559f9a78e52145e0b7ff4c159f77e5b314544f063'
    lte = cpio.entries(lte_archive)
    for name in ('usr/lib/libcrypto.so.3', 'usr/lib/libssl.so.3', 'usr/lib/libpcap.so.1',
                 'usr/lib/libpcap.so.1.10.7', 'usr/sbin/pppd', 'usr/sbin/chat',
                 'etc/ppp', 'etc/ppp/options', 'etc/ppp/cellular.chat'):
        assert name not in entries or entries[name] == lte[name], name
        entries[name] = lte[name]
    crypto_apk = args.cellular_apks / 'libcrypto3-3.5.8-r0.apk'
    assert sha(crypto_apk.read_bytes()) == '2f312c0b1099fd44e29900853d7fa95e4b61262b84459a2ba779330378b769d2'
    with tarfile.open(fileobj=io.BytesIO(gzip.decompress(crypto_apk.read_bytes())), mode='r:', ignore_zeros=True) as archive:
        legacy = archive.extractfile('usr/lib/ossl-modules/legacy.so').read()
    entries['usr/lib/ossl-modules'] = (stat.S_IFDIR | 0o755, b'', 0, 0)
    put('usr/lib/ossl-modules/legacy.so', legacy)
    for name, program in (('boardctl', 'radio4g-boardctl'), ('cellular-at', 'cellular-at'),
                          ('cellular-status', 'cellular-status'), ('cellular-control', 'cellular-control'),
                          ('cellular-ppp', 'cellular-ppp')):
        put('usr/bin/' + name, (args.app_build / program).read_bytes())
    cellular_source = REPO / 'tools/ram-test-6.18/cellular'
    for name in ('cellular-common.sh', 'cellular-power.sh', 'cellular-chat.sh'):
        data = (cellular_source / name).read_text()
        if name == 'cellular-common.sh':
            start = data.index('cellular_set() {')
            end = data.index('\ncellular_usb_parent()', start)
            data = data[:start] + 'cellular_set() {\n    cellular-control "$1" "$2" || return 1\n    sleep 1\n}\n' + data[end:]
        put('usr/bin/' + name, data.encode())
    put('usr/bin/radio4g-cellular', (SOURCE / 'packaging/persistent/cellular.sh').read_text().encode())
    if args.wifi_prefix:
        assert args.predecessor, 'r7 requires the preserved r6 predecessor'
        for root, manifest in ((args.wifi_prefix, 'SHA256SUMS'), (args.predecessor, 'SHA256SUMS')):
            for line in (root / manifest).read_text().splitlines():
                expected, name = line.split('  ', 1)
                assert sha((root / name).read_bytes()) == expected, name
        for program in ('wpa_supplicant', 'wpa_cli'):
            data = (args.wifi_prefix / 'bin' / program).read_bytes()
            assert data[:4] == b'\x7fELF' and data[18:20] == b'\x28\x00'
            put('usr/bin/' + program, data)
        put('usr/bin/radio4g-wifi-certificates', (args.app_build / 'radio4g-wifi-certificates').read_bytes())
        for name in ('usr/share/radio4g-wifi', 'usr/share/radio4g-wifi/licenses'):
            entries[name] = (stat.S_IFDIR | 0o755, b'', 0, 0)
        for path in sorted((args.wifi_prefix / 'licenses').iterdir()):
            entries['usr/share/radio4g-wifi/licenses/' + path.name] = (stat.S_IFREG | 0o644, path.read_bytes(), 0, 0)
        entries['usr/share/radio4g-wifi/build.config'] = (stat.S_IFREG | 0o644,
            (args.wifi_prefix / 'wpa_supplicant.config').read_bytes(), 0, 0)
    # Derive content ID before the generated boot script refers to that ID.
    digest = hashlib.sha256(json.dumps(target, sort_keys=True).encode())
    for name, record in sorted(entries.items()):
        digest.update(name.encode() + b'\0' + record[1])
    bundle_id = 'p4-' + digest.hexdigest()[:16]
    boot = (SOURCE / 'packaging/persistent/boot.sh').read_text()
    assert boot.count('radio4g-app start') == 1
    boot = boot.replace('radio4g-app start',
        f"printf '%s\\n' /persist/bundles/{bundle_id}/app > /run/radio4g-app-root\nradio4g-app start")
    put('usr/bin/radio4g-boot', boot.encode())
    assert entries['init'] == before['init']
    assert all(entries[k] == v for k, v in before.items() if k not in changed)
    files = {f'system/{name}': (base / 'system' / name).read_bytes()
             for name in ('zImage', 'board.dtb', 'kernel.config')}
    assert sha(files['system/zImage']) == 'eb11745e6b52d87773d2589e029b608a4ad1c133dd9f6ba0a34200facb8773bb'
    assert sha(files['system/board.dtb']) == 'a14368d05a50c91bac13af73a2b6962812b9aea29dbf5bed59e91b6f6764af78'
    for option in ('COMPAT_32BIT_TIME', 'USB_ACM', 'USB_SERIAL_OPTION', 'USB_NET_CDC_NCM', 'PPP', 'PPP_ASYNC'):
        assert ('CONFIG_' + option + '=y').encode() in files['system/kernel.config']
    files['system/initramfs.cpio.gz'] = pack.archive(entries)
    files['app/radio4g-ui'] = entries['usr/bin/radio4g-ui'][1]
    apphash = sha(files['app/radio4g-ui'])
    files['app/SHA256SUMS'] = f'{apphash}  radio4g-ui\n'.encode()
    substitutions = {'@CID@': target['cid'], '@P4_UUID@': target['p4_uuid'],
        '@BUNDLE@': bundle_id, '@APP_SHA@': apphash, '@OLD_BOOT@': target['previous_boot'],
        '@OLD_APP_SHA@': target['previous_app_sha256']}
    old_checks = '\n'.join(f"echo '{h}  /persist{target['previous_boot']}/{name}' | sha256sum -c -"
                           for name, h in sorted(target['previous_system'].items()))
    new_checks = '\n'.join(f'echo "{sha(files["system/" + name])}  $dest/boot/{name}" | sha256sum -c -'
                           for name in ('zImage', 'board.dtb', 'initramfs.cpio.gz'))
    substitutions.update({'@OLD_CHECKS@': old_checks, '@NEW_CHECKS@': new_checks})
    stage = (SOURCE / 'packaging/persistent/stage-v1.sh').read_text()
    for key, value in substitutions.items():
        stage = stage.replace(key, value)
    assert not re.search(r'@[A-Z_]+@', stage)
    files['stage-p10.sh'] = stage.encode()
    files['target.json'] = (json.dumps(target, sort_keys=True, indent=2) + '\n').encode()
    files['check-v1.sh'] = entries['usr/bin/radio4g-v1-check'][1]
    files['boot-temporary.txt'] = (f'setenv radio4g_path /bundles/{bundle_id}/boot\n'
                                  'run bootcmd_radio4g\n').encode()
    files['boot-rollback.txt'] = (f"setenv radio4g_path {target['previous_boot']}\n"
                                 'run bootcmd_radio4g\n').encode()
    files['recovery-ram.txt'] = (
        'Interrupt autoboot with the serial recorder already active. No saveenv.\n'
        'For each loady, send the indicated local file using YMODEM, then compare CRC:\n' +
        ''.join(f'loady {address}\n# send system/{name}\ncrc32 {address} 0x{len(files["system/"+name]):x}'
                f'\n# expected {zlib.crc32(files["system/"+name]):08x}\n'
                for name, address in (('zImage','0x12000000'), ('initramfs.cpio.gz','0x12c00000'), ('board.dtb','0x18000000'))) +
        "setenv bootargs 'console=ttymxc3,115200n8 earlycon rdinit=/init'\n" +
        f'bootz 0x12000000 0x12c00000:0x{len(files["system/initramfs.cpio.gz"]):x} 0x18000000\n' +
        'No radio4g.uuid: persistent boot exits before mounting storage.\n').encode()
    files['sources.tar.gz'] = tar_bytes({str(p.relative_to(REPO)).replace('\\', '/'): p.read_bytes()
        for p in SOURCE.rglob('*') if p.is_file() and '__pycache__' not in p.parts})
    source_files = {str(p.relative_to(REPO)).replace('\\', '/'): p.read_bytes()
        for root in (SOURCE, cellular_source) for p in root.rglob('*')
        if p.is_file() and '__pycache__' not in p.parts}
    source_files['tools/ram-test-6.18/common/boardctl.c'] = (REPO / 'tools/ram-test-6.18/common/boardctl.c').read_bytes()
    files['sources.tar.gz'] = tar_bytes(source_files)
    report = {'bundle_id': bundle_id, 'identity': identity, 'live_validated': False,
              'development_predecessor': 'v1-fixes-r5 / p4-eba1163e404863c6 (not installed)',
              'offline_changes': ['Microphone reserves IDs of incomplete WAV/sidecar transactions',
                  'Disabling an already-off modem preserves Wi-Fi selection',
                  'LTE UI rejects unavailable actions before stopping playback',
                  'PPP ownership published atomically before child exec; pipe EOF aborts unowned launch',
                  'Structured volatile LTE, media identity and Camera/Microphone save diagnostics',
                  'Bluetooth friendly Alias/Name independent of property order; explicit unnamed fallback',
                  'Wi-Fi UTF-8 saved SSIDs restored; hidden/unreadable SSIDs explicitly labeled',
                  'Automatic asynchronous NTP on Wi-Fi/LTE uplink, monotonic retry 1..15 min and refresh 12 h'],
              'diagnostics': {'command': 'radio4g-debug', 'storage': 'volatile /run, export before POR',
                  'cellular_rotation_bytes': 65536, 'previous_session_tail_bytes': 65536,
                  'secrets': 'No PIN/APN/password or raw AT/PPP responses in new diagnostics'},
              'baseline': str(base.relative_to(REPO)).replace('\\', '/'),
              'changed_entries': sorted(k for k in before if entries[k] != before[k]),
              'added_entries': sorted(entries.keys() - before.keys()),
              'boot_path': f'/bundles/{bundle_id}/boot',
              'rollback_boot_path': target['previous_boot'],
              'rollback_limit': 'Previous v15 boots Home but cannot save Camera/Microphone on this unit; p4 data preserved.',
              'remaining_live': ['LTE PWRMON/USB/AT/SIM, PPP IP/DNS/HTTP, Wi-Fi ownership, cancel/standby/cleanup and regressions',
                  'Bluetooth delayed names and Wi-Fi observed SSIDs compared with scan; hidden names cannot be inferred',
                  'Automatic NTP at boot/reconnect, offline/DNS/NTP failure, RTC and HTTPS, no manual time page action',
                  'Bluetooth right encoder volume/mute and reconnect on real headphones',
                  'RDS PS retry without RadioText; FM strength and DAB quality native values, NAK and stale data',
                  'Camera/WAV save, hash and reopen after POR', 'microSD enumerate/WAV/MP3/remove',
                  'FM/DAB to microphone, DAB POR, CD to BT during Play',
                  'Wi-Fi/BT/preferences retention, RTC power-off retention, update/rollback',
                  'source changes, standby, network loss, shutdown with active services'],
              'not_qualified': ['Battery/energy INA226/LTC2944 integration remains open',
                                'LTE userspace integrated offline only; no observed modem success on current unit',
                                'FM SNR: no documented T4B SNR command; signal strength is not SNR',
                                'Automatic headphones: JACK_SENSE_OLD connector is separate from codec JACK_SENSE',
                                'FM/DAB to Bluetooth: recognizable T4B PCM not yet demonstrated',
                                'Wi-Fi kernel recovery fault: requires live diagnosis'],
              'boot_artifacts': {n: {'sha256': sha(files['system/' + n]),
                  'bytes': len(files['system/' + n]), 'crc32': f'{zlib.crc32(files["system/" + n]):08x}'}
                  for n in ('zImage', 'board.dtb', 'initramfs.cpio.gz')}}
    files['preservation.json'] = (json.dumps(report, sort_keys=True, indent=2) + '\n').encode()
    if args.wifi_prefix:
        predecessor = cpio.entries(args.predecessor / 'system/initramfs.cpio.gz')
        difference = sorted(k for k in entries.keys() | predecessor.keys() if entries.get(k) != predecessor.get(k))
        allowed = {'usr/bin/radio4g-ui', 'usr/bin/radio4g-boot', 'usr/bin/wpa_supplicant',
                   'usr/bin/wpa_cli', 'usr/bin/radio4g-wifi-certificates'}
        assert all(k in allowed or k.startswith('usr/share/radio4g-wifi') for k in difference), difference
        for name in ('zImage', 'board.dtb', 'kernel.config'):
            assert files['system/' + name] == (args.predecessor / 'system' / name).read_bytes(), name
        report['development_predecessor'] = 'r6 / p4-466a92d53729acdc (not installed)'
        report['r6_changed_entries'] = difference
        report['offline_changes'].append('r7 Wi-Fi Personal/Enterprise/Open/OWE/legacy, private certificate import and versioned profiles')
        report['remaining_live'].insert(0, 'All added Wi-Fi security modes including SAE/PMF, OWE, EAP and legacy; no hardware qualification inferred')
        files['preservation.json'] = (json.dumps(report, sort_keys=True, indent=2) + '\n').encode()
        capabilities = {'release': 'r7', 'supplicant': '2.12', 'tls': 'OpenSSL 3.5.8 (static)',
            'configured': ['WPA2-PSK/CCMP', 'WPA-PSK/TKIP', 'SAE', 'PSK+SAE', 'OPEN', 'OWE',
                'WPA2-EAP', 'WPA3-EAP-SHA256', 'PEAP/MSCHAPv2', 'TTLS/PAP', 'TTLS/MSCHAPv2', 'EAP-TLS', 'WEP'],
            'excluded': ['captive portal login', 'Suite-B-192', 'EAP-SIM/AKA', 'WPS', 'DPP', 'Passpoint'],
            'live_validated': False, 'profiles': 'wifi.v2; legacy U27 imported only if v2 absent',
            'firmware_kernel_dtb': 'unchanged from r6', 'binary_sha256': {
                n: sha(entries['usr/bin/' + n][1]) for n in ('wpa_supplicant', 'wpa_cli', 'radio4g-wifi-certificates')}}
        files['wifi-capabilities.json'] = (json.dumps(capabilities, indent=2) + '\n').encode()
    files['SHA256SUMS'] = ''.join(f'{sha(data)}  {name}\n' for name, data in sorted(files.items())).encode()
    args.output.mkdir(parents=True, exist_ok=False)
    for name, data in files.items():
        path = args.output / name
        path.parent.mkdir(parents=True, exist_ok=True)
        path.write_bytes(data)
    assert cpio.entries(args.output / 'system/initramfs.cpio.gz') == entries
    transport = tar_bytes(files)
    (args.output / 'payload.tar.gz').write_bytes(transport)
    (args.output / 'TRANSFER-SHA256SUMS').write_text(f'{sha(transport)}  payload.tar.gz\n')
    print(json.dumps(report, indent=2))


if __name__ == '__main__':
    main()
