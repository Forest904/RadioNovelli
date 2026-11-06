#!/usr/bin/env python3
"""Inspect an existing system bundle without executing its contents."""
import argparse
import hashlib
import importlib.util
import json
from pathlib import Path

ROOT = Path(__file__).resolve().parents[3]


def sha(data):
    return hashlib.sha256(data).hexdigest()


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('bundle', type=Path)
    parser.add_argument('output', type=Path)
    args = parser.parse_args()
    bundle = args.bundle.resolve(strict=True)
    release = json.loads((bundle / 'release-manifest.json').read_text())
    for name, entry in release['components'].items():
        if name.startswith('boot/'):
            data = (bundle / 'system' / Path(name).name).read_bytes()
        elif name == 'app/radio4g-ui':
            data = (bundle / name).read_bytes()
        else:
            continue  # external runtime is explicitly recorded below
        if sha(data) != entry['sha256'] or len(data) != entry['bytes']:
            raise ValueError('component mismatch: ' + name)
    spec = importlib.util.spec_from_file_location('cpio', ROOT / 'tools/prototype-ui/package-persistent.py')
    cpio = importlib.util.module_from_spec(spec); spec.loader.exec_module(cpio)
    entries = cpio.entries(bundle / 'system/initramfs.cpio.gz')
    files = {name: {'mode': mode, 'bytes': len(data), 'sha256': sha(data)}
             for name, (mode, data, _, _) in sorted(entries.items())}
    config = (bundle / 'system/kernel.config').read_text()
    enabled = set(line for line in config.splitlines() if line.endswith(('=y', '=m')))
    options = ['CONFIG_COMPAT_32BIT_TIME', 'CONFIG_RTC_DRV_PCF85063', 'CONFIG_I2C_CHARDEV',
               'CONFIG_USB_ACM', 'CONFIG_USB_SERIAL_OPTION', 'CONFIG_PPP', 'CONFIG_PPP_ASYNC',
               'CONFIG_MEDIA_SUPPORT', 'CONFIG_VIDEO_OV5640', 'CONFIG_BT', 'CONFIG_SUSPEND']
    report = dict(schema='radio4g-runtime-inventory-v1', release_id=release['id'],
                  source_manifest_sha256=sha((bundle / 'release-manifest.json').read_bytes()),
                  kernel_config_sha256=sha(config.encode()),
                  kernel_options={key: next((line.split('=')[1] for line in enabled
                                              if line.startswith(key + '=')), 'disabled') for key in options},
                  files=files,
                  firmware=[n for n in files if '/firmware/' in n],
                  modules=[n for n in files if n.endswith('.ko')],
                  libraries=[n for n in files if '.so' in Path(n).name],
                  services=[n for n in files if n.startswith('usr/bin/radio4g-')],
                  browser_runtime=json.loads((bundle / 'browser/runtime-reference.json').read_text()),
                  data_contract=release['data'],
                  feature_qualification={name: 'NOT_VERIFIED' for name in
                    ('bluetooth-sink', 'camera-above-vga', 'dvd-video', 'youtube', 't4b-pcm',
                     'web-http-https-hls-mp3-aac-he-aac')})
    with args.output.open('x') as f:
        json.dump(report, f, indent=2, sort_keys=True); f.write('\n')


if __name__ == '__main__':
    main()
