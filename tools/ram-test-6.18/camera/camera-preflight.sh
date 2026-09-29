#!/bin/sh
set -eu

echo '=== camera preflight: read-only, rails must remain off ==='
echo 'Required physical checks before camera-start.sh:'
echo '  1. OV564x DVP module/flat construction is coherent with J56.'
echo '  2. J56 pin 1, FFC contact faces and end-to-end pin order verified.'
echo '  3. 3V3_CAM and 5V_CAM measured off at this prompt.'
echo '  4. No unexpected illumination or heating is present.'
echo 'The silicon model is deliberately NOT assumed: camera-start.sh reads its'
echo '0x300a/0x300b identity before any OV5640-specific register table is sent.'
echo
uname -a
zcat /proc/config.gz | grep -E 'CONFIG_(MEDIA_SUPPORT|VIDEO_DEV|VIDEO_IMX_MEDIA|VIDEO_OV5640)='
find /dev -maxdepth 1 \( -name 'media*' -o -name 'video*' -o -name 'v4l-subdev*' \) -print
echo '=== camera-related kernel log ==='
dmesg | grep -Ei 'imx.media|ipu.*csi|ov5640|camera|regulator.*camera' || true
echo '=== regulator state ==='
grep -E 'camera|radio4g_camera' /sys/kernel/debug/regulator/regulator_summary 2>/dev/null || true
echo '=== GPIO ownership ==='
grep -E 'camera|GPIO1_IO08|GPIO4_IO14|GPIO5_IO20' /sys/kernel/debug/gpio 2>/dev/null || true
camera-safe-check.sh
zcat /proc/config.gz | grep -q '^CONFIG_MUX_MMIO=y$'
zcat /proc/config.gz | grep -q '^CONFIG_VIDEO_MUX=y$'
grep -E 'CmaTotal|CmaFree' /proc/meminfo
echo 'PASS: software preflight; physical checks still require the operator.'
