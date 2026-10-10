"""Verify the packaged camera candidate, not just the build tree."""
import argparse
import gzip
import hashlib
import json
from pathlib import Path
import zlib

p = argparse.ArgumentParser()
p.add_argument('artifacts', type=Path)
p.add_argument('--audit', action='store_true', help='require ram20 register instrumentation')
p.add_argument('--passthrough', action='store_true', help='require ram21 direct UYVY capture')
p.add_argument('--dvp-diagnostic', action='store_true', help='require ram22 DVP matrix')
p.add_argument('--href', action='store_true', help='require ram24 HREF A/B/A')
args = p.parse_args()
a = args.artifacts
manifest = json.loads((a / 'manifest.json').read_text())
for name, entry in manifest.items():
    data = (a / name).read_bytes()
    assert len(data) == entry['bytes'], name
    assert hashlib.sha256(data).hexdigest() == entry['sha256'], name
    assert f'{zlib.crc32(data):08x}' == entry['uboot_crc32'], name
config = (a / 'kernel.config').read_text().splitlines()
for requirement in ('CONFIG_VIDEO_MUX=y', 'CONFIG_MUX_MMIO=y',
                    'CONFIG_VIDEO_IMX_MEDIA=y', 'CONFIG_VIDEO_OV5640=m',
                    'CONFIG_CMA=y', 'CONFIG_DMA_CMA=y',
                    'CONFIG_CMA_SIZE_MBYTES=128', 'CONFIG_COMPAT_32BIT_TIME=y'):
    assert requirement in config, requirement
archive = gzip.decompress((a / 'initramfs.cpio.gz').read_bytes())
entries = {}
pos = 0
while pos < len(archive):
    assert archive[pos:pos + 6] == b'070701'
    fields = [int(archive[pos + 6 + i*8:pos + 14 + i*8], 16) for i in range(13)]
    name = archive[pos + 110:pos + 110 + fields[11] - 1].decode()
    pos = (pos + 110 + fields[11] + 3) & ~3
    data = archive[pos:pos + fields[6]]
    pos = (pos + fields[6] + 3) & ~3
    entries[name] = (fields[1], data)
    if name == 'TRAILER!!!':
        break
for path in Path(__file__).parent.glob('camera-*.sh'):
    if path.name.endswith(('.test.sh', '-passthrough.sh', '-dvp-diagnostic.sh', '-diagnostic-export.sh')):
        continue
    mode, data = entries['usr/bin/' + path.name]
    assert mode & 0o111, path
    expected = (path.parent / 'href-capture.sh' if args.href and path.name == 'camera-capture.sh' else
                path.parent / 'camera-capture-dvp-diagnostic.sh' if
                args.dvp_diagnostic and path.name == 'camera-capture.sh' else
                path.parent / 'camera-capture-passthrough.sh' if
                args.passthrough and path.name == 'camera-capture.sh' else path)
    assert data == expected.read_bytes(), path
for name in ('modules/ov5640.ko', 'usr/bin/media-ctl', 'usr/bin/v4l2-ctl',
             'usr/lib/libv4l2.so.0', 'usr/lib/libstdc++.so.6',
             'usr/lib/libudev.so.1', 'usr/lib/libgcc_s.so.1'):
    assert name in entries, name
module = entries['modules/ov5640.ko'][1]
for marker in (
        b'RadioNovelli legacy identity gate passed before register programming',
        b'identity-first probe requires powerdown and reset GPIOs',
        b'identity module rails requested: 3V3_CAM + 5V_CAM',
        b'identity transport: SCCB split transfers with STOP',
        b'wrong chip identifier, expected 0x5640, got 0x%x'):
    assert marker in module, marker
assert b'ov5640_get_mbus_config' in module
if args.audit:
    assert b'RadioNovelli DVP audit' in module
    assert b'DVP_REG %04x=%02x' in module
if args.dvp_diagnostic:
    assert b'DVP_DIAG mode=%u clock=%02x->%02x order=%02x->%02x' in module
    assert b'dvp_diag_mode' in module
    diagnostic = entries['usr/bin/camera-photo-diagnostic-export.sh'][1]
    assert diagnostic == (Path(__file__).parent / 'camera-photo-diagnostic-export.sh').read_bytes()
    assert b'for kind in baseline pclk_flip order_02 order_04 bit_reverse restored' in diagnostic
assert b'RadioNovelli diagnostic identity hold for I2C scan' not in module
assert b'insmod' not in entries['init'][1]
capture = entries['usr/bin/camera-capture.sh'][1]
assert b'capture_pid=$!' in capture and b'watchdog_pid=$!' in capture
assert b'sleep 30' in capture and b'\ntimeout ' not in capture
assert b'media=$candidate\n\t\t\tbreak' not in capture
assert b'--set-ctrl=test_pattern=0' in capture
assert b'--set-ctrl=test_pattern=1' in capture
if args.href:
    assert b'for phase in normal inverted restored' in capture
    assert entries['usr/bin/href-export.sh'][1] == (Path(__file__).parent / 'href-export.sh').read_bytes()
elif args.dvp_diagnostic:
    assert b'baseline:0 pclk_flip:1 order_02:2 order_04:3 bit_reverse:4 restored:0' in capture
    assert b'capture_batch "$label" "/tmp/camera-$label.uyvy"' in capture
else:
    assert b'capture_batch scene /tmp/camera-scene.uyvy' in capture
    assert b'capture_batch pattern /tmp/camera-pattern.uyvy' in capture
if args.audit:
    assert b'--get-fmt-video' in capture
    assert b'negotiated media graph before streaming' in capture
if args.passthrough:
    assert b"'ipu1_csi0':2 [fmt:UYVY8_2X8/640x480 field:none]" in capture
elif args.audit:
    assert b"'ipu1_csi0':2 [fmt:AYUV32/640x480 field:none]" in capture
cleanup = entries['usr/bin/camera-cleanup.sh'][1]
assert b'/sys/bus/i2c/drivers/ov5640/unbind' in cleanup
export = entries['usr/bin/camera-photo-export.sh'][1]
assert b'printk_saved=$(cat /proc/sys/kernel/printk)' in export
assert b"printf '1\\n' > /proc/sys/kernel/printk" in export
assert export.count(b'restore_printk') >= 3
assert b'for kind in scene pattern' in export
assert b'kind=$kind bytes=614400' in export
print('PASS: hashes, required kernel options, exact packaged scripts and runtime files')
