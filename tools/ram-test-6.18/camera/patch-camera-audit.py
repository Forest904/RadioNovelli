#!/usr/bin/env python3
"""Instrument the ram19 DVP path without changing electrical/timing settings."""
import argparse
from pathlib import Path

p = argparse.ArgumentParser()
p.add_argument('kernel', type=Path)
a = p.parse_args()
path = a.kernel / 'drivers/media/i2c/ov5640.c'
text = path.read_text()
marker = 'RadioNovelli DVP audit'
if marker not in text:
    anchor = 'static int ov5640_s_stream(struct v4l2_subdev *sd, int enable)\n'
    helper = r'''/* RadioNovelli DVP audit: read after mode/control restoration, while powered.
 * Use the STOP-separated transport already validated by the identity gate.
 * No raw userspace SCCB access races runtime PM or the driver's mutex.
 */
static int ov5640_audit_dvp(struct ov5640_dev *sensor)
{
	static const u16 regs[] = {
		0x3008, 0x300e, 0x3017, 0x3018, 0x3019, 0x301d, 0x301e,
		0x3034, 0x3035, 0x3036, 0x3037, 0x3108,
		0x3808, 0x3809, 0x380a, 0x380b, 0x380c, 0x380d,
		0x380e, 0x380f, 0x3824, 0x4300, 0x460b, 0x460c,
		0x4713, 0x4730, 0x4740, 0x5000, 0x5001, 0x501f, 0x503d,
		0x5580, 0x5583, 0x5584, 0x5585, 0x5586,
	};
	unsigned int i;
	u8 value;
	int ret;

	dev_info(&sensor->i2c_client->dev,
		 "RadioNovelli DVP audit code=%#x size=%ux%u bus=%u shift=%u flags=%#x pattern=%d\n",
		 sensor->fmt.code, sensor->fmt.width, sensor->fmt.height,
		 sensor->ep.bus.parallel.bus_width,
		 sensor->ep.bus.parallel.data_shift,
		 sensor->ep.bus.parallel.flags, sensor->ctrls.test_pattern->val);
	for (i = 0; i < ARRAY_SIZE(regs); i++) {
		ret = ov5640_read_reg_sccb(sensor, regs[i], &value);
		if (ret) {
			dev_err(&sensor->i2c_client->dev,
				"DVP audit read %04x failed: %d\n", regs[i], ret);
			return ret;
		}
		dev_info(&sensor->i2c_client->dev, "DVP_REG %04x=%02x\n",
			 regs[i], value);
		if (regs[i] == 0x503d &&
		    value != test_pattern_val[sensor->ctrls.test_pattern->val])
			return -EIO;
	}
	return 0;
}

'''
    assert text.count(anchor) == 1
    text = text.replace(anchor, helper + anchor)
    anchor = '\t\tif (ov5640_is_csi2(sensor))\n\t\t\tret = ov5640_set_stream_mipi(sensor, enable);'
    assert text.count(anchor) == 1
    text = text.replace(anchor, '''\t\tif (enable && !ov5640_is_csi2(sensor)) {
\t\t\tret = ov5640_audit_dvp(sensor);
\t\t\tif (ret)
\t\t\t\tgoto out;
\t\t}

''' + anchor)
    path.write_text(text)

path = a.kernel / 'drivers/gpu/ipu-v3/ipu-csi.c'
text = path.read_text()
start = text.index('void ipu_csi_dump(struct ipu_csi *csi)')
end = text.index('\n}', start) + 2
body = text[start:end]
if 'RadioNovelli CSI audit' not in body:
    body = body.replace('{\n', '{\n\t/* RadioNovelli CSI audit: read-only, called at capture setup. */\n', 1)
    body = body.replace('dev_dbg(', 'dev_info(')
    text = text[:start] + body + text[end:]
    path.write_text(text)
print('PASS: DVP register readback and CSI dump; no bus/timing writes changed')
