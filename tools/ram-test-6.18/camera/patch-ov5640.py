#!/usr/bin/env python3
"""Make OV5640 identity fail closed before sensor-specific programming."""

import argparse
from pathlib import Path


p = argparse.ArgumentParser()
p.add_argument("kernel", type=Path)
a = p.parse_args()
source = a.kernel / "drivers/media/i2c/ov5640.c"
text = source.read_text()

old_marker = "RadioNovelli identity gate passed before register programming"
marker = "RadioNovelli legacy identity gate passed before register programming"
rail_marker = "identity module rails requested: 3V3_CAM + 5V_CAM"
mbus_marker = "RadioNovelli: propagate firmware endpoint bus settings"

rail_enable_anchor = r"""	ret = regulator_bulk_enable(OV5640_NUM_SUPPLIES, sensor->supplies);
	if (ret) {
		dev_err(&client->dev, "%s: failed to enable regulators\n",
			__func__);
		goto xclk_off;
	}
"""
rail_enable_log = rail_enable_anchor + r"""
	dev_info(&client->dev,
		 "identity module rails requested: 3V3_CAM + 5V_CAM\n");
"""


def add_dual_rail_log(source_text: str) -> str:
    if rail_marker in source_text:
        return source_text
    assert source_text.count(rail_enable_anchor) == 1, "unexpected regulator enable path"
    return source_text.replace(rail_enable_anchor, rail_enable_log, 1)


def add_mbus_config(source_text: str) -> str:
    """Expose the parsed parallel-bus flags required by i.MX IPU CSI."""
    op = "\t.get_mbus_config = ov5640_get_mbus_config,\n"
    if op in source_text:
        assert mbus_marker in source_text
        return source_text

    anchor = "static const struct v4l2_subdev_pad_ops ov5640_pad_ops = {\n"
    assert source_text.count(anchor) == 1, "unexpected OV5640 pad ops"
    helper = r"""/* RadioNovelli: propagate firmware endpoint bus settings.
 *
 * The staging i.MX IPU CSI driver requires its directly connected sensor to
 * implement get_mbus_config().  OV5640 already parses the endpoint into
 * sensor->ep, so return those exact DT-derived flags instead of duplicating
 * board polarity in the sensor driver.
 */
static int ov5640_get_mbus_config(struct v4l2_subdev *sd, unsigned int pad,
				  struct v4l2_mbus_config *config)
{
	struct ov5640_dev *sensor = to_ov5640_dev(sd);

	if (pad)
		return -EINVAL;

	config->type = sensor->ep.bus_type;
	switch (config->type) {
	case V4L2_MBUS_PARALLEL:
	case V4L2_MBUS_BT656:
		config->bus.parallel = sensor->ep.bus.parallel;
		break;
	case V4L2_MBUS_CSI2_DPHY:
		config->bus.mipi_csi2 = sensor->ep.bus.mipi_csi2;
		break;
	default:
		return -EINVAL;
	}

	return 0;
}

"""
    source_text = source_text.replace(anchor, helper + anchor, 1)
    return source_text.replace(anchor, anchor + op, 1)


def validate_identity_gate(source_text: str) -> None:
    """Reject a partial/stale patch before it can enter an initramfs."""
    helper_start = source_text.index(
        "static int ov5640_set_power_on_for_id(struct ov5640_dev *sensor)"
    )
    helper_end = source_text.index(
        "static int ov5640_set_power_on(struct ov5640_dev *sensor)",
        helper_start,
    )
    helper = source_text[helper_start:helper_end]
    assert rail_marker in helper
    for forbidden in ("ov5640_write_reg", "ov5640_mod_reg", "ov5640_load_regs"):
        assert forbidden not in helper, f"identity helper writes SCCB via {forbidden}"
    sccb_start = source_text.index(
        "static int ov5640_read_reg_sccb(struct ov5640_dev *sensor"
    )
    sccb_end = source_text.index(
        "static int ov5640_set_power_on_for_id(struct ov5640_dev *sensor)",
        sccb_start,
    )
    sccb_helper = source_text[sccb_start:sccb_end]
    assert sccb_helper.count("i2c_transfer(client->adapter, &msg, 1)") == 2
    assert "i2c_transfer(client->adapter, msg, 2)" not in sccb_helper

    probe_start = source_text.index("static int ov5640_probe(struct i2c_client *client)")
    power_index = source_text.index("ov5640_set_power_on_for_id(sensor)", probe_start)
    id_index = source_text.index("ov5640_check_chip_id(sensor)", power_index)
    off_index = source_text.index("ov5640_set_power_off(sensor)", id_index)
    marker_index = source_text.index(marker, off_index)
    resume_index = source_text.index("ov5640_sensor_resume(dev)", marker_index)
    assert power_index < id_index < off_index < marker_index < resume_index


legacy_sequence = r"""	/* Match the raw-GPIO pulse sequence used by both NXP ov564x drivers. */
	gpiod_set_value_cansleep(sensor->reset_gpio, 0);
	ov5640_power(sensor, false);
	usleep_range(5000, 10000);
	ov5640_power(sensor, true);
	usleep_range(5000, 10000);
	gpiod_set_value_cansleep(sensor->reset_gpio, 1);
	usleep_range(1000, 2000);
	gpiod_set_value_cansleep(sensor->reset_gpio, 0);
	usleep_range(5000, 10000);
	ov5640_power(sensor, false);
	usleep_range(1000, 2000);
	ov5640_power(sensor, true);
	/* Mainline documents t4 >= 20 ms from RESETB release to SCCB. */
	usleep_range(20000, 25000);

	dev_info(&client->dev,
		 "identity power: xclk=%lu Hz pwdn_raw=%d reset_raw=%d\n",
		 clk_get_rate(sensor->xclk),
		 gpiod_get_raw_value_cansleep(sensor->pwdn_gpio),
		 gpiod_get_raw_value_cansleep(sensor->reset_gpio));
	dev_info(&client->dev,
		 "identity transport: SCCB split transfers with STOP\n");
"""

identity_reads = r"""	ret = ov5640_check_chip_id(sensor);
	if (ret) {
		usleep_range(20000, 25000);
		ret = ov5640_check_chip_id(sensor);
	}
	if (ret) {
		usleep_range(50000, 60000);
		ret = ov5640_check_chip_id(sensor);
	}
	ov5640_set_power_off(sensor);
"""

if marker in text:
    text = add_dual_rail_log(text)
    text = add_mbus_config(text)
    validate_identity_gate(text)
    source.write_text(text)
    print("OV5640 identity-first patch already present")
    raise SystemExit(0)

if old_marker in text:
    old_sequence = r"""	/* Logical 1 asserts active-low RESET and active-high PWDN. */
	gpiod_set_value_cansleep(sensor->reset_gpio, 1);
	ov5640_power(sensor, false);
	usleep_range(5000, 10000);
	ov5640_power(sensor, true);
	usleep_range(1000, 2000);
	gpiod_set_value_cansleep(sensor->reset_gpio, 0);
	usleep_range(20000, 25000);
"""
    old_reads = r"""	ret = ov5640_check_chip_id(sensor);
	ov5640_set_power_off(sensor);
"""
    assert text.count(old_sequence) == 1, "unexpected v1 identity sequence"
    assert text.count(old_reads) == 1, "unexpected v1 identity read"
    text = text.replace(old_sequence, legacy_sequence, 1)
    text = text.replace(old_reads, identity_reads, 1)
    text = text.replace(old_marker, marker, 1)
    text = add_dual_rail_log(text)
    text = add_mbus_config(text)
    validate_identity_gate(text)
    source.write_text(text)
    print("Upgraded OV5640 identity gate to the NXP legacy GPIO sequence")
    raise SystemExit(0)

power_anchor = """static int ov5640_set_power_on(struct ov5640_dev *sensor)
{
"""
identity_power = r"""/*
 * SCCB uses a STOP between the 16-bit register-address phase and the read
 * phase. This is also the transaction shape used by both NXP ov564x
 * drivers. The generic mainline helper uses a combined repeated-start.
 */
static int ov5640_read_reg_sccb(struct ov5640_dev *sensor, u16 reg, u8 *val)
{
	struct i2c_client *client = sensor->i2c_client;
	struct i2c_msg msg;
	u8 addr[2] = { reg >> 8, reg & 0xff };
	int ret;

	msg.addr = client->addr;
	msg.flags = client->flags;
	msg.buf = addr;
	msg.len = sizeof(addr);
	ret = i2c_transfer(client->adapter, &msg, 1);
	if (ret != 1)
		return ret < 0 ? ret : -EIO;

	msg.flags = client->flags | I2C_M_RD;
	msg.buf = val;
	msg.len = 1;
	ret = i2c_transfer(client->adapter, &msg, 1);
	if (ret != 1)
		return ret < 0 ? ret : -EIO;

	return 0;
}

static int ov5640_read_reg16_sccb(struct ov5640_dev *sensor, u16 reg, u16 *val)
{
	u8 chip_id_hi, chip_id_lo;
	int ret;

	ret = ov5640_read_reg_sccb(sensor, OV5640_REG_CHIP_ID, &chip_id_hi);
	if (ret)
		return ret;
	ret = ov5640_read_reg_sccb(sensor, OV5640_REG_CHIP_ID + 1, &chip_id_lo);
	if (ret)
		return ret;

	*val = (chip_id_hi << 8) | chip_id_lo;
	return 0;
}

/*
 * RadioNovelli identity-only power sequence.  The stock probe calls
 * ov5640_sensor_resume(), which restores the OV5640 register tables before
 * checking 0x300a/0x300b.  This board's legacy DT deliberately used the
 * ambiguous ov564x name, so first expose only power, XCLK, PWDN and RESET.
 * No SCCB register-data write is allowed until the silicon ID is 0x5640.
 */
static int ov5640_set_power_on_for_id(struct ov5640_dev *sensor)
{
	struct i2c_client *client = sensor->i2c_client;
	int ret;

	ret = clk_prepare_enable(sensor->xclk);
	if (ret) {
		dev_err(&client->dev, "%s: failed to enable clock\n",
			__func__);
		return ret;
	}

	ret = regulator_bulk_enable(OV5640_NUM_SUPPLIES, sensor->supplies);
	if (ret) {
		dev_err(&client->dev, "%s: failed to enable regulators\n",
			__func__);
		goto xclk_off;
	}

	dev_info(&client->dev,
		 "identity module rails requested: 3V3_CAM + 5V_CAM\n");

	if (!sensor->pwdn_gpio || !sensor->reset_gpio) {
		dev_err(&client->dev,
			"identity-first probe requires powerdown and reset GPIOs\n");
		ret = -EINVAL;
		goto power_off;
	}

__LEGACY_SEQUENCE__

	return 0;

power_off:
	ov5640_power(sensor, false);
	regulator_bulk_disable(OV5640_NUM_SUPPLIES, sensor->supplies);
xclk_off:
	clk_disable_unprepare(sensor->xclk);
	return ret;
}

static int ov5640_set_power_on(struct ov5640_dev *sensor)
{
"""
identity_power = identity_power.replace("__LEGACY_SEQUENCE__\n", legacy_sequence)
assert text.count(power_anchor) == 1, "unexpected OV5640 power function"
text = text.replace(power_anchor, identity_power, 1)

check_id_read = "ret = ov5640_read_reg16(sensor, OV5640_REG_CHIP_ID, &chip_id);"
assert text.count(check_id_read) == 1, "unexpected OV5640 identity read"
text = text.replace(
    check_id_read,
    "ret = ov5640_read_reg16_sccb(sensor, OV5640_REG_CHIP_ID, &chip_id);",
    1,
)

old_probe = r"""	ret = ov5640_sensor_resume(dev);
	if (ret) {
		dev_err(dev, "failed to power on\n");
		goto free_ctrls;
	}

	pm_runtime_set_active(dev);
	pm_runtime_get_noresume(dev);
	pm_runtime_enable(dev);

	ret = ov5640_check_chip_id(sensor);
	if (ret)
		goto err_pm_runtime;

	ret = v4l2_async_register_subdev_sensor(&sensor->sd);
"""
new_probe = r"""	ret = ov5640_set_power_on_for_id(sensor);
	if (ret) {
		dev_err(dev, "failed to power on for identity check\n");
		goto free_ctrls;
	}

__IDENTITY_READS__
	if (ret)
		goto free_ctrls;

	dev_info(dev,
		 "RadioNovelli legacy identity gate passed before register programming\n");

	/* The identity is now proven; perform the normal OV5640 setup. */
	ret = ov5640_sensor_resume(dev);
	if (ret) {
		dev_err(dev, "failed to power on\n");
		goto free_ctrls;
	}

	pm_runtime_set_active(dev);
	pm_runtime_get_noresume(dev);
	pm_runtime_enable(dev);

	ret = v4l2_async_register_subdev_sensor(&sensor->sd);
"""
new_probe = new_probe.replace("__IDENTITY_READS__\n", identity_reads)
assert text.count(old_probe) == 1, "unexpected OV5640 probe sequence"
text = text.replace(old_probe, new_probe, 1)
validate_identity_gate(text)
text = add_mbus_config(text)
source.write_text(text)
print("Patched OV5640 probe to identify silicon before register programming")
