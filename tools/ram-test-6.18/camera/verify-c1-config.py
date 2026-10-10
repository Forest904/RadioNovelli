#!/usr/bin/env python3
"""Reject Kconfig normalization that loses the camera or RTC baseline."""
import re
import sys
from pathlib import Path


def settings(path):
    result = {}
    for line in Path(path).read_text().splitlines():
        enabled = re.fullmatch(r'(CONFIG_\w+)=(.*)', line)
        disabled = re.fullmatch(r'# (CONFIG_\w+) is not set', line)
        if enabled:
            result[enabled[1]] = enabled[2]
        elif disabled:
            result[disabled[1]] = 'n'
    return result


camera, rtc, actual = map(settings, sys.argv[1:])
for key, expected in camera.items():
    if key.startswith('CONFIG_RTC_'):
        continue
    assert actual.get(key, 'n') == expected, (key, expected, actual.get(key, 'n'))
for key, expected in rtc.items():
    if key.startswith('CONFIG_RTC_'):
        assert actual.get(key, 'n') == expected, (key, expected, actual.get(key, 'n'))
    elif expected != 'n':
        assert actual.get(key, 'n') == expected, (key, expected, actual.get(key, 'n'))
print('PASS: camera and RTC settings retained after olddefconfig')
