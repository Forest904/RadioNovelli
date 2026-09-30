#!/usr/bin/env python3
"""Restore the original Linux 6.18 CSI UYVY path after ram21 diagnostics."""
import argparse
from pathlib import Path

p = argparse.ArgumentParser()
p.add_argument('kernel', type=Path)
a = p.parse_args()
path = a.kernel / 'drivers/staging/media/imx/imx-media-csi.c'
source = path.read_text()
diagnostic = '''\t/* RadioNovelli diagnostic: pass parallel UYVY bytes to IDMAC unchanged.
\t * This changes the CSI-to-memory representation only. The sensor's
\t * 8-bit DVP format, pinmux and sampling polarities remain as in ram20.
\t */
\tif (mbus_cfg->type == V4L2_MBUS_PARALLEL &&
\t    mbus_cfg->bus.parallel.bus_width == 8 &&
\t    infmt->code == MEDIA_BUS_FMT_UYVY8_2X8)
\t\treturn true;

'''
if diagnostic in source:
    assert source.count(diagnostic) == 1, 'unexpected duplicate ram21 modification'
    path.write_text(source.replace(diagnostic, ''))
else:
    assert 'RadioNovelli diagnostic: pass parallel UYVY bytes' not in source
    assert source.count('return incc->bayer || is_parallel_16bit_bus(mbus_cfg) ||') == 1
print('PASS: CSI UYVY processing restored to ram20')
