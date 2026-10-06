#!/bin/sh
# Diagnostic for the documented PCF85063 on I2C0, 0x51.
# Temporary userspace fallback ONLY while no kernel RTC driver owns the device.
# UTC; no scans, reset, alarms, calibration, storage or boot configuration writes.
set -eu
export TZ=UTC0
mode=${1:-read}
case "$mode" in read|set|sync) ;; *) echo 'usage: rtc-probe.sh read|sync|set EPOCH_UTC' >&2; exit 2;; esac
[ ! -e /sys/bus/i2c/devices/0-0051/driver ] || { echo 'RTC owned by kernel; use hwclock' >&2; exit 1; }
read_regs() {
    raw=$(i2ctransfer -y 0 w1@0x51 0x00 r11)
    echo "RTC_RAW $raw"
    set -- $raw
    [ "$#" -eq 11 ] || exit 1
    ctrl=$(($1)); shift 4
    os=$(($1 & 128))
    rtc_values=''
    for mask in 127 127 63 63 7 31 255; do
        v=$(($1 & mask)); shift
        [ "$((v & 15))" -le 9 ] && [ "$((v >> 4))" -le 9 ] || exit 1
        rtc_values="$rtc_values $(((v >> 4) * 10 + (v & 15)))"
    done
    set -- $rtc_values
    rtc_text=$(printf '20%02d-%02d-%02d %02d:%02d:%02d' "$7" "$6" "$4" "$3" "$2" "$1")
    echo "RTC_UTC=$rtc_text OS=$os CTRL1=$ctrl"
}
read_regs
if [ "$mode" = set ]; then
    epoch=${2:?UTC epoch required}
    case "$epoch" in ''|*[!0-9]*) exit 2;; esac
    [ "$epoch" -ge 1767225600 ] && [ "$epoch" -le 2145916799 ] || exit 2
    [ "$((ctrl & 8))" -eq 0 ] || { echo '12-hour mode unsupported' >&2; exit 1; }
    fields=$(date -u -d "@$epoch" '+%S %M %H %d %w %m %y')
    bytes=''
    for field in $fields; do bytes="$bytes 0x$field"; done
    running=$((ctrl & 95))
    trap 'i2ctransfer -y 0 w2@0x51 0x00 "$running"' EXIT
    i2ctransfer -y 0 w2@0x51 0x00 "$((running | 32))"
    i2ctransfer -y 0 w8@0x51 0x04 $bytes
    i2ctransfer -y 0 w2@0x51 0x00 "$running"
    trap - EXIT
    read_regs
fi
if [ "$mode" != read ]; then
    [ "$os" -eq 0 ] && [ "$((ctrl & 168))" -eq 0 ] || { echo 'RTC invalid/stopped/unsupported mode' >&2; exit 1; }
fi
if [ "$mode" = sync ]; then
    rtc_epoch=$(date -u -d "$rtc_text" '+%s')
    [ "$rtc_epoch" -ge 1767225600 ] && [ "$rtc_epoch" -le 2145916799 ] || exit 1
    date -u -s "$rtc_text"
    echo "LINUX_EPOCH=$(date -u +%s) RTC_EPOCH=$rtc_epoch"
fi
