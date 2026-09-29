#!/usr/bin/env python3
"""Add bounded standby/operational holds for INA226 diagnosis; never package."""

import argparse
from pathlib import Path


parser = argparse.ArgumentParser()
parser.add_argument("kernel", type=Path)
args = parser.parse_args()
source = args.kernel / "drivers/media/i2c/ov5640.c"
text = source.read_text()

final_marker = "RadioNovelli legacy identity gate passed before register programming"
marker = "RadioNovelli diagnostic standby hold for current comparison"
assert final_marker in text, "apply the final identity gate first"
assert "RadioNovelli diagnostic identity hold for I2C scan" not in text
if marker in text:
    print("OV5640 diagnostic phase hold already present")
    raise SystemExit(0)

anchor = """\t/* Match the raw-GPIO pulse sequence used by both NXP ov564x drivers. */
"""
replacement = """\tdev_info(&client->dev,
\t\t "RadioNovelli diagnostic standby hold for current comparison\\n");
\tmsleep(3000);

\t/* Match the raw-GPIO pulse sequence used by both NXP ov564x drivers. */
"""
assert text.count(anchor) == 1, "unexpected final identity helper"
text = text.replace(anchor, replacement, 1)

read_anchor = """\tov5640_set_power_off(sensor);
\tif (ret)
\t\tgoto free_ctrls;
"""
read_replacement = """\tif (ret) {
\t\tdev_info(dev,
\t\t\t "RadioNovelli diagnostic operational hold for current comparison\\n");
\t\tmsleep(3000);
\t}
\tov5640_set_power_off(sensor);
\tif (ret)
\t\tgoto free_ctrls;
"""
assert text.count(read_anchor) == 1, "unexpected final identity read cleanup"
text = text.replace(read_anchor, read_replacement, 1)
source.write_text(text)
print("Added bounded OV5640 standby/operational current holds")
