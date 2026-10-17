"""Package r8 offline, preserving r7 and the documented installed v15 rollback.

Requires the completed ARM browser runtime and all release checks separately.
Never mounts, stages, selects a boot path or communicates with the radio.
"""
import argparse
import gzip
import io
import hashlib
import importlib.util
import json
from pathlib import Path
import re
import stat
import subprocess
import tarfile
import tempfile
import uuid
import zlib

SOURCE = Path(__file__).resolve().parent.parent
REPO = SOURCE.parent.parent


def load(name, file):
    spec = importlib.util.spec_from_file_location(name, file)
    module = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(module)
    return module


def sha(data):
    return hashlib.sha256(data).hexdigest()


def stage_template(runtime_hash):
    if not re.fullmatch('[a-f0-9]{64}', runtime_hash):
        raise ValueError('Invalid runtime checksum')
    stage = (SOURCE / 'persistent/stage-v1.sh').read_text()
    for marker in ('"$source/system" "$source/app"', 'mkdir "$dest"'):
        if stage.count(marker) != 1:
            raise ValueError('Unexpected staging template contract')
    stage = stage.replace('"$source/system" "$source/app"', '"$source/system" "$source/app" "$source/browser"')
    stage = stage.replace('mkdir "$dest"', 'mkdir "$dest"\nmkdir "$dest/browser"\ncp "$source/browser/runtime.squashfs" "$dest/browser/runtime.squashfs"')
    return stage.replace('@NEW_CHECKS@', '@NEW_CHECKS@\n' +
                         f'echo "{runtime_hash}  $dest/browser/runtime.squashfs" | sha256sum -c -')


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--baseline', type=Path, default=REPO / 'firmware/ui-prototype/v1-wifi-r7')
    parser.add_argument('--app-build', type=Path, required=True)
    parser.add_argument('--kernel-build', type=Path, required=True)
    parser.add_argument('--runtime', type=Path, required=True)
    parser.add_argument('--launcher', type=Path, required=True)
    parser.add_argument('--loop-helper', type=Path, required=True)
    parser.add_argument('--runtime-report', type=Path, required=True)
    parser.add_argument('--output', type=Path, required=True)
    args = parser.parse_args()
    if args.output.exists():
        raise ValueError('Refusing to overwrite an existing bundle')
    with tempfile.TemporaryDirectory() as temporary:
        audit_file = Path(temporary) / 'baseline.json'
        subprocess.run(['python3', str(SOURCE / 'browser/audit-baseline.py'), '--baseline', str(args.baseline),
                        '--kernel-config', str(args.kernel_build / '.config'), '--output', str(audit_file)], check=True)
        audit = json.loads(audit_file.read_text())
    cpio = load('r8_cpio', SOURCE / 'package-persistent.py')
    pack = load('r8_archive', SOURCE / 'microphone/package.py')
    oldpack = load('r8_tar', SOURCE / 'package-v1.py')
    before = cpio.entries(args.baseline / 'system/initramfs.cpio.gz')
    entries = dict(before)
    target = json.loads((args.baseline / 'target.json').read_text())
    identity = json.loads((args.app_build / 'device-identity.json').read_text())
    if identity != {k: target[k] for k in ('cid', 'p4_uuid')}:
        raise ValueError('Build identity mismatch')

    def put(name, data, mode=0o755):
        entries[name] = (stat.S_IFREG | mode, data, 0, 0)

    ui = (args.app_build / 'radio4g-ui').read_bytes()
    def arm_hard_float(data):
        return (data[:5] == b'\x7fELF\x01' and data[18:20] == b'\x28\0' and
                bool(int.from_bytes(data[36:40], 'little') & 0x400))
    if not arm_hard_float(ui):
        raise ValueError('UI must be ELF32 ARM hard-float')
    if target['cid'].encode() not in ui or uuid.UUID(target['p4_uuid']).bytes not in ui:
        raise ValueError('UI identity not embedded')
    launcher = args.launcher.read_bytes()
    if not arm_hard_float(launcher):
        raise ValueError('Launcher must be ELF32 ARM hard-float')
    loop_helper = args.loop_helper.read_bytes()
    if not arm_hard_float(loop_helper):
        raise ValueError('Loop helper must be ELF32 ARM hard-float')
    runtime = args.runtime.read_bytes()
    if runtime[:4] != b'hsqs':
        raise ValueError('Expected squashfs runtime')
    runtime_report = json.loads(args.runtime_report.read_text())
    if (runtime_report.get('runtime_sha256') != sha(runtime) or
            not runtime_report.get('dependencies_verified') or
            runtime_report.get('chromium') != '155.0.8059.84' or
            runtime_report.get('browser_variant') != 'Chromium headless_shell'):
        raise ValueError('Completed runtime dependency report required')
    for line in (args.kernel_build / 'SHA256SUMS').read_text().splitlines():
        expected, filename = line.split('  ', 1)
        if sha(Path(filename).read_bytes()) != expected:
            raise ValueError('Kernel build manifest mismatch')
    for line in (args.kernel_build / 'modules.sha256').read_text().splitlines():
        expected, filename = line.split('  ', 1)
        if sha(Path(filename).read_bytes()) != expected:
            raise ValueError('Kernel module build manifest mismatch')
    put('usr/bin/radio4g-ui', ui)
    put('usr/bin/radio4g-browser-launch', launcher)
    put('usr/bin/radio4g-browser-loop', loop_helper)
    put('usr/bin/radio4g-browser-runtime', (SOURCE / 'browser/runtime.sh').read_bytes())
    put('etc/radio4g-browser.sha256', (sha(runtime) + '\n').encode(), 0o444)
    # Rebuild every existing module with the new configuration. Never mix builds.
    module_changes = []
    for name in sorted(entries):
        if name.endswith('.ko'):
            matches = list(args.kernel_build.rglob(Path(name).name))
            if len(matches) != 1:
                raise ValueError('Ambiguous or missing rebuilt kernel module: ' + name)
            put(name, matches[0].read_bytes(), entries[name][0] & 0o777)
            module_changes.append(name)
    app = before['usr/bin/radio4g-app'][1].decode()
    if (app.count('    verify "$root/current"') != 1 or app.count('    umount /persist') != 1 or
            app.count('safe() {') != 1 or app.count('compatible() {') != 1):
        raise ValueError('Unexpected r7 app service contract')
    app = app.replace('safe() {', 'safe() {\n    radio4g-browser-launch --idle || return 1')
    app = app.replace('compatible() {',
        'compatible() {\n    [ "$("$1" --browser-api)" = radio4g-browser-v1 ] || return 1')
    app = app.replace('    verify "$root/current"',
        '    verify "$root/current"\n'
        '    [ "$("$root/current/radio4g-ui" --browser-api)" = radio4g-browser-v1 ]\n'
        '    radio4g-browser-runtime start || echo "BROWSER_RUNTIME unavailable"')
    app = app.replace('    umount /persist', '    radio4g-browser-runtime stop\n    umount /persist')
    put('usr/bin/radio4g-app', app.encode())
    kernel = (args.kernel_build / 'arch/arm/boot/zImage').read_bytes()
    config = (args.kernel_build / '.config').read_bytes()
    digest = hashlib.sha256(kernel + config + bytes.fromhex(sha(runtime)))
    for name, value in sorted(entries.items()):
        digest.update(name.encode() + b'\0' + str(value[0]).encode() + b'\0' + value[1])
    bundle_id = 'p4-' + digest.hexdigest()[:16]
    boot = before['usr/bin/radio4g-boot'][1].decode()
    old_id = 'p4-f18f3d3cd80c5b95'
    if boot.count(old_id) != 1 or boot.count('radio4g-app start') != 1:
        raise ValueError('Unexpected r7 boot contract')
    boot = boot.replace(old_id, bundle_id).replace('radio4g-app start',
        f"printf '%s\\n' /persist/bundles/{bundle_id}/browser/runtime.squashfs > /run/radio4g-browser-image\nradio4g-app start")
    put('usr/bin/radio4g-boot', boot.encode())
    difference = sorted(k for k in before.keys() | entries.keys() if before.get(k) != entries.get(k))
    allowed = {'usr/bin/radio4g-ui', 'usr/bin/radio4g-boot', 'usr/bin/radio4g-app',
               'usr/bin/radio4g-browser-launch', 'usr/bin/radio4g-browser-loop',
               'usr/bin/radio4g-browser-runtime', 'etc/radio4g-browser.sha256', *module_changes}
    if set(difference) - allowed:
        raise ValueError('Unreviewed initramfs changes')
    for name in ('usr/bin/radio4g-camera', 'usr/bin/radio4g-microphone', 'usr/bin/wpa_supplicant',
                 'usr/bin/wpa_cli', 'usr/bin/radio4g-wifi-certificates', 'init'):
        if entries[name] != before[name]:
            raise ValueError('Preservation failure: ' + name)
    files = {'system/zImage': kernel, 'system/kernel.config': config,
             'system/board.dtb': (args.baseline / 'system/board.dtb').read_bytes(),
             'system/initramfs.cpio.gz': pack.archive(entries), 'app/radio4g-ui': ui,
             'app/SHA256SUMS': f'{sha(ui)}  radio4g-ui\n'.encode(),
             'browser/runtime.squashfs': runtime, 'browser/runtime-report.json': args.runtime_report.read_bytes(),
             'target.json': (args.baseline / 'target.json').read_bytes(),
             'wifi-capabilities.json': (args.baseline / 'wifi-capabilities.json').read_bytes(),
             'boot-rollback.txt': (args.baseline / 'boot-rollback.txt').read_bytes(),
             'check-v1.sh': (args.baseline / 'check-v1.sh').read_bytes()}
    if len(files['system/initramfs.cpio.gz']) >= 0x18000000 - 0x12c00000:
        raise ValueError('Initramfs overlaps the fixed DTB load address')
    if len(kernel) >= 0x12c00000 - 0x12000000:
        raise ValueError('Kernel overlaps the fixed initramfs load address')
    stage = stage_template(sha(runtime))
    substitutions = {'@CID@': target['cid'], '@P4_UUID@': target['p4_uuid'], '@BUNDLE@': bundle_id,
        '@APP_SHA@': sha(ui), '@OLD_BOOT@': target['previous_boot'], '@OLD_APP_SHA@': target['previous_app_sha256'],
        '@OLD_CHECKS@': '\n'.join(f"echo '{h}  /persist{target['previous_boot']}/{n}' | sha256sum -c -"
            for n, h in sorted(target['previous_system'].items())),
        '@NEW_CHECKS@': '\n'.join(f'echo "{sha(files["system/" + n])}  $dest/boot/{n}" | sha256sum -c -'
            for n in ('zImage', 'board.dtb', 'initramfs.cpio.gz'))}
    for key, value in substitutions.items():
        stage = stage.replace(key, value)
    if re.search(r'@[A-Z_]+@', stage):
        raise ValueError('Unresolved staging template')
    files['stage-p10.sh'] = stage.encode()
    capabilities = json.loads(files['wifi-capabilities.json'])
    capabilities['inherited_from_release'] = 'r7'
    capabilities['firmware_kernel_dtb'] = 'Wi-Fi firmware and DTB preserved from r7; kernel rebuilt with browser isolation/storage options'
    files['wifi-capabilities.json'] = (json.dumps(capabilities, sort_keys=True, indent=2) + '\n').encode()
    files['boot-temporary.txt'] = f'setenv radio4g_path /bundles/{bundle_id}/boot\nrun bootcmd_radio4g\n'.encode()
    files['recovery-ram.txt'] = ('Serial capture first; interrupt autoboot. No saveenv.\n' + ''.join(
        f'loady {address}\n# send system/{name}\ncrc32 {address} 0x{len(files["system/"+name]):x}\n'
        f'# expected {zlib.crc32(files["system/"+name]):08x}\n'
        for name, address in (('zImage', '0x12000000'), ('initramfs.cpio.gz', '0x12c00000'), ('board.dtb', '0x18000000'))) +
        "setenv bootargs 'console=ttymxc3,115200n8 earlycon rdinit=/init'\n" +
        f'bootz 0x12000000 0x12c00000:0x{len(files["system/initramfs.cpio.gz"]):x} 0x18000000\n' +
        'No radio4g.uuid: no persistent mount. Browser runtime requires separate RAM transfer, not included in initramfs.\n').encode()
    installed_bytes = sum(len(files[n]) for n in ('system/zImage', 'system/board.dtb',
        'system/initramfs.cpio.gz', 'app/radio4g-ui', 'browser/runtime.squashfs'))
    # Geometry is known; current free space is deliberately not inferred from
    # another radio's df capture. Preserve room for the installed v15 and tar.
    rollback = REPO / 'firmware/ui-prototype/initial-v15-new-radio' / ('variant-' + target['cid'])
    rollback_system_bytes = 0
    for name, expected in target['previous_system'].items():
        data = (rollback / 'system' / name).read_bytes()
        if sha(data) != expected:
            raise ValueError('Installed v15 reference differs: ' + name)
        rollback_system_bytes += len(data)
    # The in-place UUID correction of the installed UI did not change its size.
    rollback_bytes = rollback_system_bytes + (rollback / 'app/radio4g-ui').stat().st_size
    retained_transfer_bytes = (rollback / 'payload.tar.gz').stat().st_size
    reserved_bytes = 350 * 1024 * 1024 // 20
    margin_bytes = 16 * 1024 * 1024
    minimum_total = installed_bytes + rollback_bytes + retained_transfer_bytes + reserved_bytes + margin_bytes
    if minimum_total >= 350 * 1024 * 1024:
        raise ValueError('Candidate cannot fit documented p10 geometry while preserving v15 and retained transfer')
    report = {'bundle_id': bundle_id, 'release': 'r8', 'live_validated': False,
        'chromium_version': runtime_report.get('chromium'),
        'browser_variant': runtime_report.get('browser_variant'),
        'baseline_candidate': old_id, 'installed_rollback': target['previous_boot'], 'identity': identity,
        'changed_entries': difference, 'kernel_config_changes': audit['kernel_config_changes'],
        'runtime_sha256': sha(runtime), 'preserved': ['r7 Wi-Fi userspace and firmware', 'Camera', 'Microphone', 'DTB', 'init'],
        'required_live': ['sandbox and namespace startup', 'peak RAM and CPU at 1024x600',
            'touch/focus and page interaction', 'crash/close cleanup', 'all legacy peripherals on modified kernel',
            'network loss and TLS/clock', 'p10 capacity and transactional update/rollback'],
        'runtime_policy': {'memory_max_bytes': 805306368, 'swap_max_bytes': 0, 'pids_max': 256,
            'profile_tmpfs_bytes': 268435456, 'shm_tmpfs_bytes': 67108864, 'disk_cache_bytes': 16777216,
            'media_cache_bytes': 8388608, 'downloads': 'denied', 'persistent_history': False, 'audio': 'muted; legacy stopped'},
        'installed_bytes': installed_bytes,
        'p10_budget': {'partition_bytes': 350 * 1024 * 1024, 'rollback_bytes': rollback_bytes,
            'retained_v15_transfer_bytes': retained_transfer_bytes, 'assumed_reserved_bytes': reserved_bytes,
            'margin_bytes': margin_bytes, 'minimum_total_bytes': minimum_total,
            'current_free_space_verified': False,
            'qualification': 'geometry bound only; staging independently checks df before any remount'}}
    files['preservation.json'] = (json.dumps(report, indent=2, sort_keys=True) + '\n').encode()
    source_files = {str(p.relative_to(REPO)).replace('\\', '/'): p.read_bytes()
        for directory in (SOURCE, REPO / 'tools/ram-test-6.18/cellular') for p in directory.rglob('*')
        if p.is_file() and '__pycache__' not in p.parts}
    source_files['tools/ram-test-6.18/common/boardctl.c'] = (REPO / 'tools/ram-test-6.18/common/boardctl.c').read_bytes()
    files['sources.tar.gz'] = oldpack.tar_bytes(source_files)
    files['SHA256SUMS'] = ''.join(f'{sha(data)}  {name}\n' for name, data in sorted(files.items())).encode()
    args.output.mkdir(parents=True)
    for name, data in files.items():
        path = args.output / name
        path.parent.mkdir(parents=True, exist_ok=True)
        path.write_bytes(data)
        if name == 'app/radio4g-ui' or name.endswith('.sh'):
            path.chmod(0o755)
    # The generic legacy tar helper marks only *.sh executable. The r8 UI
    # is also executed after extraction, including on native ext4.
    buffer = io.BytesIO()
    with tarfile.open(fileobj=buffer, mode='w', format=tarfile.USTAR_FORMAT) as archive:
        for name, data in sorted(files.items()):
            entry = tarfile.TarInfo(name)
            entry.size = len(data)
            entry.mode = 0o755 if name.endswith('.sh') or name == 'app/radio4g-ui' else 0o644
            archive.addfile(entry, io.BytesIO(data))
    transport = gzip.compress(buffer.getvalue(), mtime=0)
    (args.output / 'payload.tar.gz').write_bytes(transport)
    (args.output / 'TRANSFER-SHA256SUMS').write_text(f'{sha(transport)}  payload.tar.gz\n')
    print(json.dumps(report, indent=2))


if __name__ == '__main__':
    main()
