#!/bin/sh
# Read-only gate, run before manually changing the time in a fresh boot.
set -eu
export TZ=UTC0
expected=${1:?usage: check-rtc-live.sh valid|invalid}
rtc=/sys/class/rtc/rtc0
[ "$(cat "$rtc/name")" = 'rtc-pcf85063 0-0051' ]
case "$(readlink -f "$rtc/device")" in */0-0051) ;; *) exit 1;; esac
[ -c /dev/rtc0 ]
echo "RTC_HCTOSYS=$(cat "$rtc/hctosys") LINUX_UTC=$(date -u)"
case "$expected" in
valid)
    [ "$(cat "$rtc/hctosys")" = 1 ]
    hwclock -u -f /dev/rtc0
    before=$(cat "$rtc/since_epoch")
    system=$(date -u +%s)
    [ "$system" -ge 1767225600 ]
    delta=$((system - before))
    [ "$delta" -ge -2 ] && [ "$delta" -le 2 ]
    sleep 3
    after=$(cat "$rtc/since_epoch")
    [ "$after" -gt "$before" ]
    echo "RTC_BOOT_VALID delta_seconds=$delta advancing=$((after - before))"
    ;;
invalid)
    [ "$(cat "$rtc/hctosys")" = 0 ]
    if hwclock -u -f /dev/rtc0; then
        echo 'Unexpected readable RTC in invalid-clock test' >&2; exit 1
    fi
    dmesg | grep 'Power loss detected, invalid time'
    echo RTC_BOOT_INVALID_REJECTED
    ;;
*) exit 2;;
esac
[ "$(cat /proc/sys/kernel/tainted)" = 0 ]
