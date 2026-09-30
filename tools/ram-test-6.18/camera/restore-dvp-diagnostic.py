#!/usr/bin/env python3
"""Remove the ram22-only OV5640 DVP experiment from a shared build tree."""
import argparse
from pathlib import Path

p = argparse.ArgumentParser()
p.add_argument('kernel', type=Path)
a = p.parse_args()
path = a.kernel / 'drivers/media/i2c/ov5640.c'
source = path.read_text()
marker = '/* RadioNovelli DVP diagnostic mode:'
if marker in source:
    assert source.count(marker) == 1
    start = source.index(marker)
    end = source.index('static int ov5640_s_stream(', start)
    source = source[:start] + source[end:]
    snippet = '''\t\tif (enable && !ov5640_is_csi2(sensor)) {
\t\t\tret = ov5640_diagnose_dvp(sensor);
\t\t\tif (ret)
\t\t\t\tgoto out;
\t\t\tret = ov5640_audit_dvp(sensor);'''
    assert source.count(snippet) == 1
    source = source.replace(snippet, '''\t\tif (enable && !ov5640_is_csi2(sensor)) {
\t\t\tret = ov5640_audit_dvp(sensor);''')
    path.write_text(source)
else:
    assert 'ov5640_diagnose_dvp' not in source
print('PASS: OV5640 DVP diagnostic mode absent from non-ram22 build')
