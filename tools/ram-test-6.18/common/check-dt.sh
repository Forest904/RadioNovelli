#!/bin/bash
set -euo pipefail
WORK=${RADIONOVELLI_BUILD_ROOT:-$HOME/radionovelli-6.18}
export PATH="$WORK/schema-venv/bin:$PATH"
SRC=$WORK/linux-6.18.52
dt-mk-schema -j "$SRC/Documentation/devicetree/bindings" > "$WORK/schemas.json"
dt-validate -s "$WORK/schemas.json" -l 'fsl-imx-uart:max98088:wlcore:mmc-pwrseq-simple:fsl-imx-esdhc:fsl-imx-i2c:gpio-hog:memory:chosen:simple-card:fsl,ssi:fsl,imx-audmux:fixed-clock:fsl,imx6q-ldb:pwm-backlight:edt-ft5x06:rotary-encoder:gpio-keys' "$WORK/build/arch/arm/boot/dts/nxp/imx/imx6dl-radionovelli-ram.dtb"
