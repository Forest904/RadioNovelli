#!/usr/bin/env python3
"""Sample the i.MX6 GPIO_0 pad input while CLKO runs; never package."""

import argparse
from pathlib import Path


parser = argparse.ArgumentParser()
parser.add_argument("kernel", type=Path)
args = parser.parse_args()
source = args.kernel / "drivers/media/i2c/ov5640.c"
text = source.read_text()

final_marker = "RadioNovelli legacy identity gate passed before register programming"
marker = "RadioNovelli diagnostic XCLK pad samples"
assert final_marker in text, "apply the final identity gate first"
assert "RadioNovelli diagnostic" not in text

include_anchor = "#include <linux/gpio/consumer.h>\n"
assert text.count(include_anchor) == 1
text = text.replace(include_anchor, include_anchor + "#include <linux/io.h>\n", 1)

anchor = """\tdev_info(&client->dev,
\t\t "identity power: xclk=%lu Hz pwdn_raw=%d reset_raw=%d\\n",
\t\t clk_get_rate(sensor->xclk),
\t\t gpiod_get_raw_value_cansleep(sensor->pwdn_gpio),
\t\t gpiod_get_raw_value_cansleep(sensor->reset_gpio));
"""
replacement = anchor + """
\t/* GPIO1_PSR bit 0 reflects the GPIO_0/CLKO pad input on i.MX6DL. */
\t{
\t\tvoid __iomem *gpio1 = ioremap(0x0209c000, SZ_4K);
\t\tunsigned int low = 0, high = 0;

\t\tif (!gpio1) {
\t\t\tdev_err(&client->dev, "diagnostic GPIO1 ioremap failed\\n");
\t\t} else {
\t\t\tfor (unsigned int i = 0; i < 500000; i++) {
\t\t\t\tif (readl_relaxed(gpio1 + 0x8) & BIT(0))
\t\t\t\t\thigh++;
\t\t\t\telse
\t\t\t\t\tlow++;
\t\t\t\tcpu_relax();
\t\t\t}
\t\t\tiounmap(gpio1);
\t\t\tdev_info(&client->dev,
\t\t\t\t "RadioNovelli diagnostic XCLK pad samples low=%u high=%u\\n",
\t\t\t\t low, high);
\t\t}
\t}
"""
assert text.count(anchor) == 1, "unexpected final identity log"
text = text.replace(anchor, replacement, 1)
source.write_text(text)
print("Added read-only i.MX6 XCLK pad sampling diagnostic")
