#!/bin/bash
set -euo pipefail
WORK=${RADIONOVELLI_BUILD_ROOT:-$HOME/radionovelli-6.18}
export PATH="$WORK/schema-venv/bin:$PATH"
SRC=$WORK/linux-6.18.52
DTB=$WORK/build/arch/arm/boot/dts/nxp/imx/imx6dl-radionovelli-ram.dtb
dt-mk-schema -j "$SRC/Documentation/devicetree/bindings" > "$WORK/schemas.json"
dt-validate -s "$WORK/schemas.json" -l 'fsl-imx-uart:ti,bluetooth:max98088:wlcore:mmc-pwrseq-simple:fsl-imx-esdhc:fsl-imx-i2c:gpio-hog:memory:chosen:simple-card:fsl,ssi:fsl,imx-audmux:fixed-clock:fsl,imx6q-ldb:pwm-backlight:edt-ft5x06:rotary-encoder:gpio-keys' "$DTB"

# Module 5 uses a board-specific hybrid UART wiring: DCE flow control with
# only the data pad functions swapped.  Assert the compiled DTB, not just the
# DTS text, so a later edit cannot silently recreate either failed candidate.
UART3=/soc/bus@2100000/serial@21ec000
BT=$UART3/bluetooth
UART3_PINS=/soc/bus@2000000/pinctrl@20e0000/uart3grp
test "$(fdtget -t s "$DTB" "$UART3" status)" = okay
fdtget "$DTB" "$UART3" uart-has-rtscts >/dev/null
if fdtget "$DTB" "$UART3" fsl,dte-mode >/dev/null 2>&1; then
	echo 'UART3 must remain DCE; fsl,dte-mode reverses the validated CTS path' >&2
	exit 1
fi
test "$(fdtget -t s "$DTB" "$BT" compatible)" = ti,wl1837-st
test "$(fdtget -t u "$DTB" "$BT" max-speed)" = 3000000
test "$(fdtget -t x "$DTB" "$UART3_PINS" fsl,pins)" = \
	'160 530 0 2 0 1b0b1 180 550 908 4 2 1b0b1 168 538 0 2 0 1b0b1 164 534 90c 2 0 1b0b1'

# Module 7 must keep the four cellular outputs on their production-DT GPIOs
# and PWRMON as a pulled-up input.  No automatic modem sequencer is present.
CELLULAR_PINS=/soc/bus@2000000/pinctrl@20e0000/cellularsafetygrp
test "$(fdtget -t x "$DTB" "$CELLULAR_PINS" fsl,pins)" = \
	'b8 3cc 0 5 0 130b0 108 41c 0 5 0 130b0 ec 400 0 5 0 130b0 22c 5fc 0 5 0 130b0 294 67c 0 5 0 1b0b0'
test "$(fdtget -t s "$DTB" / model)" = \
	'RadioNovelli i.MX6DL RAM integrated module 7 cellular investigation'
