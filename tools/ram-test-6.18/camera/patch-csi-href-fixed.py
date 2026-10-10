#!/usr/bin/env python3
"""Apply the ram24 HREF result to CSI0 parallel UYVY, without a runtime knob."""
import argparse
from pathlib import Path

p = argparse.ArgumentParser()
p.add_argument('kernel', type=Path)
a = p.parse_args()
path = a.kernel / 'drivers/gpu/ipu-v3/ipu-csi.c'
s = path.read_text()
assert 'camera_href_invert' not in s
assert 'CSI_TESTGEN pass=' not in s
marker = '/* RadioNovelli CSI0 parallel UYVY HREF polarity, validated by ram24. */'
assert marker not in s
if '#include <linux/of.h>' not in s:
    s = '#include <linux/of.h>\n' + s
anchor = '\t/* Set the CSI_SENS_CONF register remaining fields */'
assert s.count(anchor) == 1
s = s.replace(anchor, '''\t/* The board's OV5640 pixels arrive during the complementary HREF
\t * interval. Keep the other polarities and bus ordering unchanged.
\t */
\tif (of_machine_is_compatible("fsl,imx6dl-lnk001") &&
\t    csi->id == 0 && mbus_cfg->type == V4L2_MBUS_PARALLEL &&
\t    infmt->code == MEDIA_BUS_FMT_UYVY8_2X8)
\t\tcfg.hsync_pol ^= 1;

''' + anchor)
anchor = '\tipu_csi_write(csi, data, CSI_SENS_CONF);'
assert s.count(anchor) == 1
s = s.replace(anchor, anchor + '''
\tif (of_machine_is_compatible("fsl,imx6dl-lnk001") &&
\t    csi->id == 0 && mbus_cfg->type == V4L2_MBUS_PARALLEL &&
\t    infmt->code == MEDIA_BUS_FMT_UYVY8_2X8) {
\t\tu32 actual = ipu_csi_read(csi, CSI_SENS_CONF);

\t\tdev_info(csi->ipu->dev,
\t\t\t "CSI_HREF_FIXED expected=%08x actual=%08x\\n", data, actual);
\t\tif (actual != data) {
\t\t\tret = -EIO;
\t\t\tgoto out_unlock;
\t\t}
\t}
''')
s = s.replace('/* The board\'s OV5640 pixels', marker + '\n\t/* The board\'s OV5640 pixels')
path.write_text(s)
print('PASS: fixed CSI0 UYVY HREF polarity and readback')
