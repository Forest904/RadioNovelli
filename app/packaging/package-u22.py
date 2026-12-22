"""Package offline U22 app with pinned U28a ALSA/BlueALSA runtime; never deploy."""
import argparse
import gzip
import hashlib
import importlib.util
import json
import shutil
import stat
import subprocess
import tarfile
from pathlib import Path

def sha(path): return hashlib.sha256(path.read_bytes()).hexdigest()

def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--app', type=Path, required=True)
    parser.add_argument('--output', type=Path, required=True)
    parser.add_argument('--dbus-source', type=Path, required=True)
    parser.add_argument('--media-root', type=Path, required=True)
    args = parser.parse_args()
    source = Path(__file__).resolve().parents[1]
    repo = source.parent
    spec = importlib.util.spec_from_file_location('persistent', source / 'packaging/package-persistent.py')
    persistent = importlib.util.module_from_spec(spec); spec.loader.exec_module(persistent)
    baseline = repo / 'firmware/ram-test-6.18/artifacts-u28a-development-r4/system/initramfs.cpio.gz'
    expected = '7817a7486963187497a97ce3be08aaf1b200069c7073247922fd553001a3ec31'
    assert sha(baseline) == expected, 'Not the archived installed U28a image'
    entries = persistent.entries(baseline)
    required = ['usr/bin/bluetoothd', 'usr/bin/bluealsa', 'usr/bin/bluealsa-cli',
                'usr/bin/bluetoothctl', 'usr/bin/btmgmt', 'usr/bin/dbus-daemon',
                'usr/bin/dbus-uuidgen', 'etc/dbus-1/dbus-radio4g.conf',
                'lib/firmware/ti-connectivity/TIInit_11.8.32.bts',
                'usr/bin/aplay', 'usr/lib/libasound.so.2.0.0',
                'usr/lib/alsa-lib/libasound_module_pcm_bluealsa.so',
                'etc/alsa/conf.d/20-bluealsa.conf',
                'usr/share/alsa/alsa.conf', 'lib/ld-musl-armhf.so.1']
    inventory = {}
    for name in required:
        assert name in entries and stat.S_ISREG(entries[name][0]), name
        inventory[name] = hashlib.sha256(entries[name][1]).hexdigest()
    assert 'usr/lib/libasound.so.2' in entries and stat.S_ISLNK(entries['usr/lib/libasound.so.2'][0])
    assert entries['usr/lib/libasound.so.2'][1] == b'libasound.so.2.0.0'
    assert b'bluetooth-start.sh\n' not in entries['init'][1]
    out = args.output.resolve(); out.mkdir(parents=True, exist_ok=False)
    shutil.copyfile(args.app, out / 'radio4g-ui')
    shutil.copyfile(source / 'packaging/persistent/bluetooth-services.sh', out / 'bluetooth-services.sh')
    (out / 'radio4g-ui.gz').write_bytes(gzip.compress(args.app.read_bytes(), mtime=0))
    (out / 'RUNTIME-SHA256SUMS').write_text(''.join(f'{value}  /{name}\n' for name, value in inventory.items()))
    licenses = out / 'licenses'; licenses.mkdir()
    shutil.copyfile(args.dbus_source / 'COPYING', licenses / 'DBus-COPYING')
    shutil.copyfile(repo / 'firmware/ui-prototype/deps/DejaVu-LICENSE.txt', licenses / 'DejaVu-LICENSE.txt')
    shutil.copyfile(repo / 'firmware/ui-prototype/deps/lvgl-9.3.0/LICENCE.txt', licenses / 'LVGL-LICENSE.txt')
    shutil.copytree(args.media_root / 'licenses', licenses / 'media')
    shutil.copyfile(args.media_root / 'radio4g-media.json', out / 'media-manifest.json')
    manifest = {
        'milestone': 'U22', 'implemented': True, 'live_validated': False,
        'preserved_open_gates': ['U18', 'U19', 'U20', 'U21-error-paths', 'U27', 'FM-to-Bluetooth'],
        'app_sha256': sha(out / 'radio4g-ui'), 'service_helper_sha256': sha(out / 'bluetooth-services.sh'),
        'baseline_initramfs_sha256': expected, 'baseline_runtime_inventory': inventory,
        'runtime': 'BlueZ 5.85 + BlueALSA 4.3.1 + ALSA aplay/plug + D-Bus from installed U28a/ram13q; hci0 from POR',
        'client': 'libdbus 1.14.10 statically linked; runtime daemons/libraries unchanged',
        'client_archive_sha256': sha(repo / 'firmware/ui-prototype/deps/dbus-1.14.10.tar.xz'),
        'client_arm_library_sha256': sha(args.dbus_source.parent / 'dbus-arm/lib/libdbus-1.a'),
        'app_only_update': True,
        'bundle_includes_volatile_helper': True,
        'audio_matrix': {
            'FM': {'internal': 'live enabled', 'external': 'disabled', 'wired_headphones': 'disabled',
                   'bluetooth': 'blocked pending recognizable T4B PCM'},
            'CD': {'internal': 'live enabled', 'external': 'disabled', 'wired_headphones': 'disabled',
                   'bluetooth': 'candidate enabled: CD 44100 S16 stereo converted to A2DP 48000; live retest required'},
            'Web': {'internal': 'live enabled', 'external': 'disabled', 'wired_headphones': 'disabled',
                    'bluetooth': 'live validated with Beats Fit Pro: 48000 S16 stereo'},
            'microSD': {'internal': 'offline U18-U20', 'external': 'disabled',
                        'wired_headphones': 'disabled', 'bluetooth': 'disabled'},
        },
        'service_lifetime': 'explicit helper in /tmp; services survive app close/update; repeat start after POR',
        'bond_storage': '/var/lib/bluetooth in rootfs RAM; no U27 persistence claim',
        'rollback': 'radio4g-app rollback restores installed U21; services not killed by app; optional helper stop only with no connected devices',
        'source_head': subprocess.check_output(['git', 'rev-parse', 'HEAD'], cwd=repo, text=True).strip(),
        'source_files': {str(p.relative_to(repo)): sha(p) for p in sorted(source.rglob('*'))
                         if p.is_file() and '__pycache__' not in p.parts and 'node_modules' not in p.parts},
    }
    (out / 'manifest.json').write_text(json.dumps(manifest, indent=2) + '\n')
    (out / 'SHA256SUMS').write_text(''.join(f'{sha(p)}  {p.relative_to(out).as_posix()}\n'
        for p in sorted(out.rglob('*')) if p.is_file()))
    archive = out.with_suffix('.tar.gz')
    with archive.open('wb') as raw, gzip.GzipFile(fileobj=raw, mode='wb', mtime=0, filename='') as compressed:
        with tarfile.open(fileobj=compressed, mode='w') as tar:
            for p in sorted(out.rglob('*')):
                if not p.is_file(): continue
                info = tar.gettarinfo(str(p), arcname=p.relative_to(out).as_posix())
                info.uid=info.gid=0; info.uname=info.gname=''; info.mtime=1750000000
                info.mode=0o755 if p.name in ('radio4g-ui','bluetooth-services.sh') else 0o644
                with p.open('rb') as file: tar.addfile(info,file)
    archive.with_suffix(archive.suffix + '.sha256').write_text(f'{sha(archive)}  {archive.name}\n')
    print(json.dumps({'app_sha256': manifest['app_sha256'], 'bundle_sha256': sha(archive), 'bundle': str(archive)}, indent=2))

if __name__ == '__main__': main()
