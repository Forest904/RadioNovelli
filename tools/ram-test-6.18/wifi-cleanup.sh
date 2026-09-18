#!/bin/sh
set -u

if [ -r /run/wpa_supplicant.pid ]; then
	kill "$(cat /run/wpa_supplicant.pid)" 2>/dev/null || true
fi
sleep 1
ifconfig wlan0 0.0.0.0 2>/dev/null || true
ifconfig wlan0 down 2>/dev/null || true
rm -f /run/wpa.conf /run/wpa-scan.conf /run/wpa_supplicant.pid /run/wpa_supplicant.log
rmdir /run/wpa_supplicant 2>/dev/null || true
rmmod wlcore_sdio 2>/dev/null || true
rmmod wl18xx 2>/dev/null || true
rmmod wlcore 2>/dev/null || true

echo "wifi_modules=$(grep -Ec '^(wlcore_sdio|wl18xx|wlcore) ' /proc/modules)"
echo "wpa_processes=$(ps | grep -c '[w]pa_supplicant')"
echo "tainted=$(cat /proc/sys/kernel/tainted)"
