#!/usr/bin/env python3
"""RAM-only HREF acceptance experiment; never alter the sensor or PCLK."""
import argparse
from pathlib import Path

p = argparse.ArgumentParser()
p.add_argument('kernel', type=Path)
a = p.parse_args()
path = a.kernel / 'drivers/gpu/ipu-v3/ipu-csi.c'
s = path.read_text()
assert 'CSI_TESTGEN pass=' not in s, 'Restore ram23 first'
marker = '/* RadioNovelli HREF acceptance experiment. */'
if marker not in s:
    anchor = 'int ipu_csi_init_interface(struct ipu_csi *csi,\n'
    assert s.count(anchor) == 1
    s = s.replace(anchor, marker + '''
static unsigned int camera_href_invert;
module_param(camera_href_invert, uint, 0644);
MODULE_PARM_DESC(camera_href_invert, "RAM diagnostic: invert CSI0 HREF acceptance, 0/1");

''' + anchor)
    anchor = '\tu32 width, height, data = 0;'
    assert s.count(anchor) == 1
    s = s.replace(anchor, anchor + '\n\tu32 href_invert = READ_ONCE(camera_href_invert);\n\tbool href_test;')
    anchor = '\t/* Set the CSI_SENS_CONF register remaining fields */'
    assert s.count(anchor) == 1
    s = s.replace(anchor, '''\t/* Sample the complementary HREF interval; all other settings stay fixed.
\t * Only stream setup consumes the parameter, never an active stream.
\t */
\thref_test = csi->id == 0 && mbus_cfg->type == V4L2_MBUS_PARALLEL &&
\t\t    infmt->code == MEDIA_BUS_FMT_UYVY8_2X8;
\tif (href_invert > 1 || (href_invert && !href_test))
\t\treturn -EINVAL;
\tif (href_test)
\t\tcfg.hsync_pol ^= href_invert;

''' + anchor)
    anchor = '\tipu_csi_write(csi, data, CSI_SENS_CONF);'
    assert s.count(anchor) == 1
    s = s.replace(anchor, anchor + '''
\tif (href_test) {
\t\tu32 actual = ipu_csi_read(csi, CSI_SENS_CONF);

\t\tdev_info(csi->ipu->dev,
\t\t\t "CSI_HREF_TEST invert=%u hsync=%u pclk=%u vsync=%u expected=%08x actual=%08x\\n",
\t\t\t href_invert, cfg.hsync_pol, cfg.pixclk_pol,
\t\t\t cfg.vsync_pol, data, actual);
\t\tif (actual != data) {
\t\t\tret = -EIO;
\t\t\tgoto out_unlock;
\t\t}
\t}
''')
    path.write_text(s)
print('PASS: CSI0 HREF-only diagnostic, default baseline, setup readback')
