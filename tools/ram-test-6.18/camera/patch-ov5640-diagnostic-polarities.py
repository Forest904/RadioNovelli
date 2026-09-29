#!/usr/bin/env python3
"""Try all physical PWDN/RESET pairs with ID reads only; never package."""

import argparse
from pathlib import Path


parser = argparse.ArgumentParser()
parser.add_argument("kernel", type=Path)
args = parser.parse_args()
source = args.kernel / "drivers/media/i2c/ov5640.c"
text = source.read_text()

final_marker = "RadioNovelli legacy identity gate passed before register programming"
marker = "RadioNovelli diagnostic raw state pwdn=%d reset=%d"
assert final_marker in text, "apply the final identity gate first"
assert "RadioNovelli diagnostic" not in text

anchor = """\tret = ov5640_check_chip_id(sensor);
\tif (ret) {
\t\tusleep_range(20000, 25000);
\t\tret = ov5640_check_chip_id(sensor);
\t}
\tif (ret) {
\t\tusleep_range(50000, 60000);
\t\tret = ov5640_check_chip_id(sensor);
\t}
\tov5640_set_power_off(sensor);
\tif (ret)
\t\tgoto free_ctrls;
"""
replacement = """\t/* Diagnostic-only: exhaust physical control polarities without writes. */
\tfor (int pwdn_raw = 0; pwdn_raw <= 1; pwdn_raw++) {
\t\tfor (int reset_raw = 0; reset_raw <= 1; reset_raw++) {
\t\t\tgpiod_set_raw_value_cansleep(sensor->pwdn_gpio, pwdn_raw);
\t\t\tgpiod_set_raw_value_cansleep(sensor->reset_gpio, reset_raw);
\t\t\t/* Allow an external read-only bus scan and INA226 sample. */
\t\t\tmsleep(2000);
\t\t\tdev_info(dev,
\t\t\t\t "RadioNovelli diagnostic raw state pwdn=%d reset=%d\\n",
\t\t\t\t pwdn_raw, reset_raw);
\t\t\tret = ov5640_check_chip_id(sensor);
\t\t\tif (!ret)
\t\t\t\tdev_info(dev,
\t\t\t\t\t "RadioNovelli diagnostic identity ACK pwdn=%d reset=%d\\n",
\t\t\t\t\t pwdn_raw, reset_raw);
\t\t}
\t}
\tov5640_set_power_off(sensor);
\t/* Never enter normal OV5640 programming from a diagnostic module. */
\tret = -ENODEV;
\tgoto free_ctrls;
"""
assert text.count(anchor) == 1, "unexpected final identity read block"
text = text.replace(anchor, replacement, 1)
source.write_text(text)
print("Added exhaustive read-only OV5640 control-polarity diagnostic")
