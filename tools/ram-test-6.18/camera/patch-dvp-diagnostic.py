#!/usr/bin/env python3
"""Add a bounded, runtime-selectable OV5640 DVP timing/order experiment."""
import argparse
from pathlib import Path

p = argparse.ArgumentParser()
p.add_argument('kernel', type=Path)
a = p.parse_args()
path = a.kernel / 'drivers/media/i2c/ov5640.c'
source = path.read_text()
marker = 'RadioNovelli DVP diagnostic mode'
if marker not in source:
    anchor = 'static int ov5640_s_stream(struct v4l2_subdev *sd, int enable)\n'
    helper = r'''/* RadioNovelli DVP diagnostic mode: one change per stream, no rebind.
 * Mode 0: known PCLK level, normal order; 1: invert PCLK; 2: DVP order 0x02;
 * 3: DVP order 0x04; 4: reverse data bit order (0x01).
 * Only the three documented order bits and the PCLK polarity bit may change.
 */
static unsigned int radionovelli_dvp_diag_mode;
module_param_named(dvp_diag_mode, radionovelli_dvp_diag_mode, uint, 0644);
MODULE_PARM_DESC(dvp_diag_mode, "RadioNovelli DVP diagnostic mode 0..4");

static int ov5640_diagnose_dvp(struct ov5640_dev *sensor)
{
	static const u8 order[] = { 0x00, 0x00, 0x02, 0x04, 0x01 };
	unsigned int mode = READ_ONCE(radionovelli_dvp_diag_mode);
	u8 clock, data_order, want_clock, want_order, verify;
	int ret;

	if (mode >= ARRAY_SIZE(order))
		return -EINVAL;
	ret = ov5640_read_reg_sccb(sensor, 0x4740, &clock);
	if (ret)
		return ret;
	ret = ov5640_read_reg_sccb(sensor, 0x4745, &data_order);
	if (ret)
		return ret;
	want_clock = (clock & ~BIT(5)) | (mode == 1 ? 0 : BIT(5));
	want_order = (data_order & ~0x07) | order[mode];
	ret = ov5640_write_reg(sensor, 0x4740, want_clock);
	if (ret)
		return ret;
	ret = ov5640_write_reg(sensor, 0x4745, want_order);
	if (ret)
		return ret;
	ret = ov5640_read_reg_sccb(sensor, 0x4740, &verify);
	if (ret || verify != want_clock)
		return ret ? ret : -EIO;
	ret = ov5640_read_reg_sccb(sensor, 0x4745, &verify);
	if (ret || verify != want_order)
		return ret ? ret : -EIO;
	dev_info(&sensor->i2c_client->dev,
		 "DVP_DIAG mode=%u clock=%02x->%02x order=%02x->%02x\n",
		 mode, clock, want_clock, data_order, want_order);
	return 0;
}

'''
    assert source.count(anchor) == 1
    source = source.replace(anchor, helper + anchor)
    anchor = '''\t\tif (enable && !ov5640_is_csi2(sensor)) {
\t\t\tret = ov5640_audit_dvp(sensor);'''
    replacement = '''\t\tif (enable && !ov5640_is_csi2(sensor)) {
\t\t\tret = ov5640_diagnose_dvp(sensor);
\t\t\tif (ret)
\t\t\t\tgoto out;
\t\t\tret = ov5640_audit_dvp(sensor);'''
    assert source.count(anchor) == 1
    source = source.replace(anchor, replacement)
    path.write_text(source)
print('PASS: bounded DVP timing/order modes and readback at each stream-on')
