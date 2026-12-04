#!/bin/sh
# Credentials and TLS client material are staged only under /run in the rescue.
set -eu
[ -s /run/wpa.conf ] && [ ! -L /run/wpa.conf ]
[ "$(ls -ld /run/wpa.conf | cut -c1-10)" = -rw------- ]
wifi-probe.sh driver
ifconfig wlan0 up
mkdir -p /run/wpa_supplicant
[ ! -e /run/wpa_supplicant.pid ]
wpa_supplicant -B -Dnl80211 -iwlan0 -c/run/wpa.conf -P/run/wpa_supplicant.pid
i=0
while [ "$i" -lt 30 ]; do
    if wpa_cli -p/run/wpa_supplicant -iwlan0 status | grep -q '^wpa_state=COMPLETED$'; then
        udhcpc -i wlan0 -s /usr/bin/storage25-lease -q -n -t 5 -T 3
        ifconfig wlan0
        exit 0
    fi
    i=$((i + 1))
    sleep 1
done
wifi-cleanup.sh
exit 1
