#!/usr/bin/env python3
"""Add a bounded power hold after failed identity reads for a live I2C scan.

This diagnostic patch is intentionally not called by common/build.sh.
"""

import argparse
from pathlib import Path


p = argparse.ArgumentParser()
p.add_argument("kernel", type=Path)
a = p.parse_args()
source = a.kernel / "drivers/media/i2c/ov5640.c"
text = source.read_text()
marker = "RadioNovelli diagnostic identity hold for I2C scan"
if marker in text:
    print("OV5640 diagnostic hold already present")
    raise SystemExit(0)

anchor = """\tov5640_set_power_off(sensor);
\tif (ret)
\t\tgoto free_ctrls;
"""
replacement = f"""\tif (ret) {{
\t\tdev_info(dev, \"{marker}\\n\");
\t\tmsleep(3000);
\t}}
\tov5640_set_power_off(sensor);
\tif (ret)
\t\tgoto free_ctrls;
"""
assert text.count(anchor) == 1, "unexpected identity cleanup sequence"
source.write_text(text.replace(anchor, replacement, 1))
print("Added bounded OV5640 diagnostic identity hold")
