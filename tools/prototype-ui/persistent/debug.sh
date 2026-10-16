#!/bin/sh
# Bounded read-only diagnostic export to the active serial capture/stdout.
# No AT commands, credentials, mounts, GPIO writes or automatic eMMC writes.
set -eu
echo RADIO4G_DEBUG_BEGIN
printf 'uptime '; cat /proc/uptime
printf 'kernel '; uname -r
printf 'tainted '; cat /proc/sys/kernel/tainted
if [ -r /etc/radio4g-device-identity ]; then cat /etc/radio4g-device-identity; fi
for file in /run/cellular/events.previous.log /run/cellular/events.log \
    /run/radio4g-ui.previous.log /run/radio4g-ui.log \
    /run/radio4g-camera-service.previous.log /run/radio4g-camera-service.log; do
    [ -f "$file" ] && [ ! -L "$file" ] || continue
    echo "LOG $file"
    # Export fixed structured diagnostics only; no raw AT/PPP payloads.
    tail -c 65536 "$file" | grep -E '^(mono_s=|CELLULAR_|UI_CELLULAR_|MEDIA_ERROR|CAM_SAVE_RESULT|CAM_CHILD|MIC_SAVE_RESULT|MIC_SAVED|UI_AUDIO_CLEANUP|UI_SHUTDOWN_REQUEST)' || :
done
echo RADIO4G_DEBUG_END
