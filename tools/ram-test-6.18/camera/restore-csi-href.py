#!/usr/bin/env python3
"""Remove the ram24-only HREF probe without affecting historical builders."""
import argparse
from pathlib import Path
p = argparse.ArgumentParser()
p.add_argument('kernel', type=Path)
a = p.parse_args()
path = a.kernel / 'drivers/gpu/ipu-v3/ipu-csi.c'
s = path.read_text()
marker = '/* RadioNovelli HREF acceptance experiment. */'
if marker in s:
    start = s.index(marker)
    end = s.index('int ipu_csi_init_interface(', start)
    s = s[:start] + s[end:]
    s = s.replace('\n\tu32 href_invert = READ_ONCE(camera_href_invert);\n\tbool href_test;', '')
    start = s.index('\t/* Sample the complementary HREF interval;')
    end = s.index('\t/* Set the CSI_SENS_CONF register remaining fields */', start)
    s = s[:start] + s[end:]
    start = s.index('\tif (href_test) {\n\t\tu32 actual')
    end = s.index('\n\t/* Set CCIR registers */', start)
    s = s[:start] + s[end:]
    path.write_text(s)
assert 'camera_href_invert' not in s
print('PASS: HREF experiment absent')
