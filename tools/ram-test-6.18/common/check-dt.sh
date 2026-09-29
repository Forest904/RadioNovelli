#!/bin/bash
set -euo pipefail
WORK=${RADIONOVELLI_BUILD_ROOT:-$HOME/radionovelli-6.18}
export PATH="$WORK/schema-venv/bin:$PATH"
SRC=$WORK/linux-6.18.52
DTB=${1:-$WORK/build/arch/arm/boot/dts/nxp/imx/imx6dl-radionovelli-ram.dtb}
[ -f "$DTB" ] || { echo "DTB not found: $DTB" >&2; exit 2; }
dt-mk-schema -j "$SRC/Documentation/devicetree/bindings" > "$WORK/schemas.json"
dt-validate -s "$WORK/schemas.json" -l 'fsl-imx-uart:ti,bluetooth:max98088:wlcore:mmc-pwrseq-simple:fsl-imx-esdhc:fsl-imx-i2c:gpio-hog:memory:chosen:simple-card:fsl,ssi:fsl,imx-audmux:fixed-clock:fsl,imx6q-ldb:pwm-backlight:edt-ft5x06:rotary-encoder:gpio-keys:ovti,ov5640:video-mux:fsl,imx-capture-subsystem' "$DTB"

# Module 5 follows the physical carrier UART3 paths. GPIO6_IO09 must also hold
# the common active-low UART-translator OE low. Assert the compiled DTB, not
# just the DTS text, so a later edit cannot regress the verified mapping.
UART3=/soc/bus@2100000/serial@21ec000
BT=$UART3/bluetooth
UART3_PINS=/soc/bus@2000000/pinctrl@20e0000/uart3grp
BT_TRANSLATOR_PINS=/soc/bus@2000000/pinctrl@20e0000/bttranslatorgrp
BT_TRANSLATOR_HOG=/soc/bus@2000000/gpio@20b0000/bt-translator-enable-hog
test "$(fdtget -t s "$DTB" "$UART3" status)" = okay
fdtget "$DTB" "$UART3" uart-has-rtscts >/dev/null
if fdtget "$DTB" "$UART3" dmas >/dev/null 2>&1 ||
	fdtget "$DTB" "$UART3" dma-names >/dev/null 2>&1; then
	echo 'UART3 must use the live-verified PIO path' >&2
	exit 1
fi
if fdtget "$DTB" "$UART3" fsl,dte-mode >/dev/null 2>&1; then
	echo 'UART3 must remain in the live-verified default mode' >&2
	exit 1
fi
test "$(fdtget -t s "$DTB" "$BT" compatible)" = ti,wl1837-st
test "$(fdtget -t u "$DTB" "$BT" max-speed)" = 3000000
test "$(fdtget -t x "$DTB" "$UART3_PINS" fsl,pins)" = \
	'160 530 0 2 0 1b0b1 180 550 908 4 2 1b0b1 164 534 0 2 0 1b0b1 168 538 90c 2 1 1b0b1'
test "$(fdtget -t x "$DTB" "$BT_TRANSLATOR_PINS" fsl,pins)" = \
	'2a8 690 0 5 0 130b0'
test "$(fdtget -t x "$DTB" "$BT_TRANSLATOR_HOG" gpios)" = '9 0'
fdtget "$DTB" "$BT_TRANSLATOR_HOG" gpio-hog >/dev/null
fdtget "$DTB" "$BT_TRANSLATOR_HOG" output-low >/dev/null

# Module 7 must keep the four cellular outputs on their production-DT GPIOs
# and PWRMON as a pulled-up input.  No automatic modem sequencer is present.
CELLULAR_PINS=/soc/bus@2000000/pinctrl@20e0000/cellularsafetygrp
test "$(fdtget -t x "$DTB" "$CELLULAR_PINS" fsl,pins)" = \
	'b8 3cc 0 5 0 130b0 108 41c 0 5 0 130b0 ec 400 0 5 0 130b0 22c 5fc 0 5 0 130b0 294 67c 0 5 0 1b0b0'
test "$(fdtget -t s "$DTB" / model)" = \
	'RadioNovelli i.MX6DL RAM integrated module 6 camera investigation'

# Module 6 camera is described end-to-end but fail-closed: OV5640 is a module
# and initramfs has no automatic module loader.  Neither rail is boot-on; the
# sensor driver consumes both J56 module rails.  Control GPIOs follow the
# recovered Android camera node and RN_BOARD sheets 7/23.
CAMERA=/soc/bus@2100000/i2c@21a0000/camera@3c
CAMERA_EP=$CAMERA/port/endpoint
CSI_PARALLEL=/soc/bus@2000000/iomuxc-gpr@20e0000/ipu1_csi0_mux/port@4/endpoint
CAMERA_3V3=/regulator-radio4g-camera-3v3
CAMERA_5V=/regulator-radio4g-camera-5v
test "$(fdtget -t s "$DTB" "$CAMERA" compatible)" = ovti,ov5640
test "$(fdtget -t x "$DTB" "$CAMERA" reg)" = 3c
test "$(fdtget -t s "$DTB" "$CAMERA" clock-names)" = xclk
case $(fdtget -t x "$DTB" "$CAMERA" clocks) in *' c9') ;; *) exit 1 ;; esac
test "$(fdtget -t x "$DTB" "$CAMERA" assigned-clock-rates)" = '16e3600 0'
CAMERA_3V3_PHANDLE=$(fdtget -t x "$DTB" "$CAMERA_3V3" phandle)
CAMERA_5V_PHANDLE=$(fdtget -t x "$DTB" "$CAMERA_5V" phandle)
test "$(fdtget -t x "$DTB" "$CAMERA" AVDD-supply)" = "$CAMERA_5V_PHANDLE"
test "$(fdtget -t x "$DTB" "$CAMERA" DVDD-supply)" = "$CAMERA_3V3_PHANDLE"
test "$(fdtget -t x "$DTB" "$CAMERA" DOVDD-supply)" = "$CAMERA_3V3_PHANDLE"
GPIO5_PHANDLE=$(fdtget -t x "$DTB" /soc/bus@2000000/gpio@20ac000 phandle)
test "$(fdtget -t x "$DTB" "$CAMERA" powerdown-gpios)" = "$GPIO5_PHANDLE 14 0"
test "$(fdtget -t x "$DTB" "$CAMERA" reset-gpios)" = "$GPIO5_PHANDLE 18 1"
test "$(fdtget -t u "$DTB" "$CAMERA_EP" bus-width)" = 8
test "$(fdtget -t u "$DTB" "$CAMERA_EP" hsync-active)" = 1
test "$(fdtget -t u "$DTB" "$CAMERA_EP" vsync-active)" = 1
test "$(fdtget -t u "$DTB" "$CAMERA_EP" pclk-sample)" = 1
test "$(fdtget -t x "$DTB" "$CAMERA_EP" remote-endpoint)" = \
	"$(fdtget -t x "$DTB" "$CSI_PARALLEL" phandle)"
case $(fdtget -t x "$DTB" "$CAMERA_3V3" gpio) in *' 8 0') ;; *) exit 1 ;; esac
case $(fdtget -t x "$DTB" "$CAMERA_5V" gpio) in *' e 0') ;; *) exit 1 ;; esac
test "$(fdtget -t u "$DTB" "$CAMERA_3V3" startup-delay-us)" = 10000
test "$(fdtget -t u "$DTB" "$CAMERA_5V" startup-delay-us)" = 10000
if fdtget "$DTB" "$CAMERA_3V3" regulator-boot-on >/dev/null 2>&1 ||
	fdtget "$DTB" "$CAMERA_5V" regulator-boot-on >/dev/null 2>&1; then
	echo 'Camera rails must remain off until explicit sensor-driver loading' >&2
	exit 1
fi
if fdtget "$DTB" /soc/bus@2000000/gpio@20ac000/camera-flash-pwm-safe-hog gpios >/dev/null 2>&1; then
	echo 'GPIO5_IO20 is PWDN and must not also be claimed by a flash hog' >&2
	exit 1
fi
if fdtget "$DTB" /soc/bus@2000000/pinctrl@20e0000/cameraflashsafegrp fsl,pins >/dev/null 2>&1; then
	echo 'GPIO5_IO20 must have one pinctrl owner: the OV5640 PWDN group' >&2
	exit 1
fi
test "$(fdtget -t x "$DTB" /soc/bus@2000000/pinctrl@20e0000/cameraparallelgrp fsl,pins)" = \
	'54 368 0 0 0 b0b1 58 36c 0 0 0 b0b1 5c 370 0 0 0 b0b1 60 374 0 0 0 b0b1 64 378 0 0 0 b0b1 68 37c 0 0 0 b0b1 6c 380 0 0 0 b0b1 70 384 0 0 0 b0b1 94 3a8 0 0 0 b0b1 90 3a4 0 0 0 b0b1 98 3ac 0 0 0 b0b1'
test "$(fdtget -t x "$DTB" /soc/bus@2000000/pinctrl@20e0000/cameracontrolslegacygrp fsl,pins)" = \
	'8c 3a0 0 5 0 130b0 7c 390 0 5 0 130b0'
test "$(fdtget -t x "$DTB" /soc/bus@2000000/pinctrl@20e0000/cameraxclkgrp fsl,pins)" = \
	'230 600 0 3 0 130b0'
