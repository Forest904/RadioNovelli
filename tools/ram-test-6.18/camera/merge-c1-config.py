#!/usr/bin/env python3
"""Combine the ram24 camera configuration with the persistent RTC baseline."""
import argparse
import re
from pathlib import Path

p = argparse.ArgumentParser()
p.add_argument('--camera', type=Path, required=True)
p.add_argument('--rtc', type=Path, required=True)
p.add_argument('--output', type=Path, required=True)
a = p.parse_args()


def settings(path):
    result = {}
    for line in path.read_text().splitlines():
        enabled = re.fullmatch(r'(CONFIG_\w+)=(.*)', line)
        disabled = re.fullmatch(r'# (CONFIG_\w+) is not set', line)
        if enabled:
            result[enabled[1]] = enabled[2]
        elif disabled:
            result[disabled[1]] = 'n'
    return result


camera = settings(a.camera)
rtc = settings(a.rtc)
rtc_keys = (
    'CONFIG_RTC_CLASS', 'CONFIG_RTC_DRV_PCF85063', 'CONFIG_RTC_HCTOSYS',
    'CONFIG_RTC_HCTOSYS_DEVICE', 'CONFIG_RTC_I2C_AND_SPI',
    'CONFIG_RTC_INTF_DEV', 'CONFIG_RTC_INTF_PROC', 'CONFIG_RTC_INTF_SYSFS',
    'CONFIG_RTC_NVMEM',
    'CONFIG_RTC_SYSTOHC',
)
assert all(rtc[key] != 'n' for key in rtc_keys if key != 'CONFIG_RTC_SYSTOHC')
assert rtc['CONFIG_RTC_SYSTOHC'] == 'n'
for key in ('CONFIG_COMPAT_32BIT_TIME', 'CONFIG_VIDEO_IMX_MEDIA',
            'CONFIG_CMA', 'CONFIG_DMA_CMA'):
    assert camera[key] == 'y', key
assert camera['CONFIG_VIDEO_OV5640'] == 'm'
assert camera['CONFIG_CMA_SIZE_MBYTES'] == '128'
for key, value in rtc.items():
    if key not in rtc_keys and value != 'n' and camera.get(key, 'n') == 'n':
        raise SystemExit(f'RTC baseline option would be lost: {key}={value}')

lines = a.camera.read_text().splitlines(keepends=True)
seen = set()
for index, line in enumerate(lines):
    match = re.match(r'(CONFIG_\w+)=|# (CONFIG_\w+) is not set', line)
    if not match:
        continue
    key = match[1] or match[2]
    if key in rtc_keys:
        seen.add(key)
        lines[index] = (f'# {key} is not set\n' if rtc[key] == 'n'
                        else f'{key}={rtc[key]}\n')
for key in rtc_keys:
    if key not in seen:
        lines.append(f'# {key} is not set\n' if rtc[key] == 'n'
                     else f'{key}={rtc[key]}\n')
a.output.write_text(''.join(lines))
combined = settings(a.output)
assert all(combined[key] == rtc[key] for key in rtc_keys)
print('PASS: camera config with RTC baseline options; run kernel olddefconfig next')
