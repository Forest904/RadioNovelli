#!/usr/bin/env python3
"""Add a CSI-internal A/B generator for the RAM-only ram23 test."""
import argparse
from pathlib import Path

p = argparse.ArgumentParser()
p.add_argument('kernel', type=Path)
a = p.parse_args()
path = a.kernel / 'drivers/gpu/ipu-v3/ipu-csi.c'
source = path.read_text()
if 'RadioNovelli CSI internal A/B generator' not in source:
    anchor = 'int ipu_csi_init_interface(struct ipu_csi *csi,\n'
    assert source.count(anchor) == 1
    source = source.replace(anchor,
        '/* RadioNovelli CSI internal A/B generator, CSI0 only. */\n'
        'static unsigned int radionovelli_testgen_streams;\n\n' + anchor)
    anchor = '\tu32 width, height, data = 0;\n\tv4l2_std_id std;'
    assert source.count(anchor) == 1
    source = source.replace(anchor,
        '\tu32 width, height, data = 0;\n'
        '\tu32 testgen_div = 0, testgen_rgb, testgen_reg;\n'
        '\tbool testgen;\n\tv4l2_std_id std;')
    anchor = '\t/* Set the CSI_SENS_CONF register remaining fields */\n'
    assert source.count(anchor) == 1
    source = source.replace(anchor, r'''\t/* Use the sensor graph, replacing only the pixel source inside CSI0. */
\ttestgen = csi->id == 0 && mbus_cfg->type == V4L2_MBUS_PARALLEL &&
\t\t  infmt->code == MEDIA_BUS_FMT_UYVY8_2X8;
\tif (testgen) {
\t\ttestgen_div = clk_get_rate(csi->clk_ipu) / 24000000;
\t\tif (!testgen_div || testgen_div > 256)
\t\t\treturn -ERANGE;
\t\ttestgen_div--;
\t}

'''.replace(r'\t', '\t') + anchor)
    anchor = '\tdev_dbg(csi->ipu->dev, "CSI_SENS_CONF = 0x%08X\\n",'
    assert source.count(anchor) == 1
    source = source.replace(anchor, r'''\tif (testgen) {
\t\t/* Alternate red and green; the CSI test source must change the raw. */
\t\ttestgen_rgb = (++radionovelli_testgen_streams & 1) ?
\t\t\t      0x000000ff : 0x0000ff00;
\t\tdata = ipu_csi_read(csi, CSI_SENS_CONF);
\t\tdata = (data & ~CSI_SENS_CONF_DIVRATIO_MASK) |
\t\t\t(testgen_div << CSI_SENS_CONF_DIVRATIO_SHIFT);
\t\tipu_csi_write(csi, data, CSI_SENS_CONF);
\t\ttestgen_reg = CSI_TEST_GEN_MODE_EN | testgen_rgb;
\t\tipu_csi_write(csi, testgen_reg, CSI_TST_CTRL);
\t\tif (ipu_csi_read(csi, CSI_TST_CTRL) != testgen_reg) {
\t\t\tret = -EIO;
\t\t\tgoto out_unlock;
\t\t}
\t\tdev_info(csi->ipu->dev,
\t\t\t "CSI_TESTGEN pass=%u rgb=%06x div=%u reg=%08x\n",
\t\t\t radionovelli_testgen_streams, testgen_rgb,
\t\t\t testgen_div, testgen_reg);
\t}

'''.replace(r'\t', '\t') + anchor)
    anchor = 'int ipu_csi_disable(struct ipu_csi *csi)\n{\n\tipu_module_disable(csi->ipu, csi->module);'
    assert source.count(anchor) == 1
    source = source.replace(anchor, r'''int ipu_csi_disable(struct ipu_csi *csi)
{
\tunsigned long flags;
\tu32 data;

\tspin_lock_irqsave(&csi->lock, flags);
\tdata = ipu_csi_read(csi, CSI_TST_CTRL);
\tif (data & CSI_TEST_GEN_MODE_EN) {
\t\tipu_csi_write(csi, 0, CSI_TST_CTRL);
\t\tdata = ipu_csi_read(csi, CSI_SENS_CONF);
\t\tipu_csi_write(csi, data & ~CSI_SENS_CONF_DIVRATIO_MASK,
\t\t\t      CSI_SENS_CONF);
\t\tdev_info(csi->ipu->dev, "CSI_TESTGEN disabled\n");
\t}
\tspin_unlock_irqrestore(&csi->lock, flags);
\tipu_module_disable(csi->ipu, csi->module);'''.replace(r'\t', '\t'))
    path.write_text(source)
print('PASS: CSI0 internal A/B generator with readback and stream-off cleanup')
