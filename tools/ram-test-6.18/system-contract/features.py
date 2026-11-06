#!/usr/bin/env python3
"""Pin offline userspace prerequisites; never infer live feature support."""
import argparse
import hashlib
import json
import os
from pathlib import Path
import re
import subprocess
import sys

ROOT = Path(__file__).resolve().parents[3]


def digest(path):
    return hashlib.sha256(path.read_bytes()).hexdigest()


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--inventory', type=Path, required=True)
    parser.add_argument('--output', type=Path, required=True)
    args = parser.parse_args()
    work = Path(os.environ['RADIONOVELLI_BUILD_ROOT'])
    media = work / 'firmware/ui-prototype/media-arm/install'
    subprocess.run([sys.executable, ROOT / 'tools/prototype-ui/web-media-manifest.py', 'verify', media], check=True)
    config = (media / 'config_components.h').read_text()
    enabled = set(re.findall(r'^#define (CONFIG_\w+) 1$', config, re.M))
    inv = json.loads(args.inventory.read_text()); files = inv['files']
    web = {name: 'CONFIG_' + option in enabled for name, option in {
        'http': 'HTTP_PROTOCOL', 'https': 'HTTPS_PROTOCOL', 'hls': 'HLS_DEMUXER',
        'mp3': 'MP3FLOAT_DECODER', 'aac-lc-and-he-aac': 'AAC_DECODER',
    }.items()}
    report = dict(schema='radio4g-feature-prerequisites-v1',
        inventory_sha256=digest(args.inventory),
        web=dict(configuration=web, media_manifest=json.loads((media / 'radio4g-media.json').read_text()),
                 ownership='FFmpeg/mbedTLS static libraries linked into app; CA pinned by app build',
                 live='NOT_VERIFIED; AAC decoder presence does not qualify HE-AAC profiles'),
        bluetooth_sink=dict(required={n: n in files for n in ('usr/bin/bluealsa','usr/bin/bluealsa-cli')},
                            ownership='BlueZ/BlueALSA and ALSA plugins belong to system runtime',
                            probe='Explicit bluealsa --help/version, supported profiles and PCM endpoints; no daemon reconfiguration by inventory',
                            live='NOT_VERIFIED; A2DP Source evidence does not qualify Sink'),
        camera=dict(required={n: n in files for n in ('modules/ov5640.ko','usr/bin/radio4g-camera-preview')},
                    ownership='kernel/DTB/module in system; Camera service API v1 fixed',
                    probe='radio4g-system-probe --camera-capabilities /dev/videoN; then explicit acquisition with qualified lifecycle',
                    live='VGA historical only; above VGA/autofocus NOT_VERIFIED'),
        dvd=dict(ownership='USB/SCSI and filesystem support in system; decoder dependencies must be selected before video feature',
                 probe='radio4g-system-probe --optical-capabilities /dev/srN',
                 video_decoder_ready=False, live='NOT_VERIFIED; CD-DA is separate'),
        browser=dict(runtime=inv['browser_runtime'], ownership='external read-only runtime fixed by hash, API v2',
                     probe='existing host isolation and target local clip before network/YouTube', live='NOT_VERIFIED on new candidate'),
        t4b_pcm=dict(required={n: n in files for n in ('usr/bin/pcm-capture-probe','usr/bin/tinycap','usr/bin/tinymix')},
                     ownership='TinyALSA SYNC_PTR system tools; existing INB1/INB2 diagnostic path',
                     probe='exclusive manual tuner/codec session, current speaker route disabled, known signal, bounded RAM capture; never concurrently with app',
                     live='NOT_VERIFIED; nonzero PCM is not signal identity'),
        limitations=['Kernel capability flags do not prove wiring or actual power control',
                     'Dynamic ELF/loader requirements must be validated by final ARM/QEMU gate',
                     'DVD video decoder selection remains a product prerequisite, not implemented feature'])
    with args.output.open('x') as f:
        json.dump(report, f, indent=2, sort_keys=True); f.write('\n')


if __name__ == '__main__': main()
