#!/usr/bin/env python3
"""Capture the parallel UYVY bytes through the CSI/SMFC generic-data path."""
import argparse
from pathlib import Path

p = argparse.ArgumentParser()
p.add_argument('kernel', type=Path)
a = p.parse_args()
path = a.kernel / 'drivers/staging/media/imx/imx-media-csi.c'
source = path.read_text()
marker = 'RadioNovelli diagnostic: pass parallel UYVY bytes to IDMAC unchanged'
if marker not in source:
    old = '''\tif (mbus_cfg->type == V4L2_MBUS_BT656) // including BT.1120
\t\treturn false;

\treturn incc->bayer || is_parallel_16bit_bus(mbus_cfg) ||'''
    new = '''\tif (mbus_cfg->type == V4L2_MBUS_BT656) // including BT.1120
\t\treturn false;

\t/* RadioNovelli diagnostic: pass parallel UYVY bytes to IDMAC unchanged.
\t * This changes the CSI-to-memory representation only. The sensor's
\t * 8-bit DVP format, pinmux and sampling polarities remain as in ram20.
\t */
\tif (mbus_cfg->type == V4L2_MBUS_PARALLEL &&
\t    mbus_cfg->bus.parallel.bus_width == 8 &&
\t    infmt->code == MEDIA_BUS_FMT_UYVY8_2X8)
\t\treturn true;

\treturn incc->bayer || is_parallel_16bit_bus(mbus_cfg) ||'''
    assert source.count(old) == 1, 'unexpected CSI passthrough decision'
    source = source.replace(old, new)
    path.write_text(source)
print('PASS: 8-bit parallel UYVY uses IDMAC passthrough')
