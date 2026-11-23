#!/bin/sh
set -eu
echo "=== optical probe (read-only) ==="
uname -a
cat /proc/cmdline
echo "--- hub power/reset state before DVD_EN ---"
grep -H . /sys/class/regulator/regulator.*/name \
    /sys/class/regulator/regulator.*/state 2>/dev/null || true
# Hub RESET_N is now released by each controller's DT supply before EHCI probe.
# DAB power remains off throughout this probe.
scsi_field() {
    sed 's/[[:space:]]*$//' "/sys/block/sr0/device/$1" 2>/dev/null
}
if [ "$(scsi_field vendor)" = PIONEER ] &&
   [ "$(scsi_field model)" = 'DVD-RW  DVR-K06' ] &&
   [ "$(scsi_field rev)" = Q609 ]; then
    echo "Pioneer Q609 already enumerated: preserving DVD_EN"
else
    echo "dvd_power 1" > /run/board.fifo
    sleep 5
fi
echo "--- USB topology ---"
for d in /sys/bus/usb/devices/*; do
    [ -f "$d/idVendor" ] || continue
    printf '%s %s:%s ' "${d##*/}" "$(cat "$d/idVendor")" "$(cat "$d/idProduct")"
    cat "$d/product" 2>/dev/null || echo
done
echo "--- optical block devices ---"
ls -l /dev/sr* /dev/sg* 2>/dev/null || true
cat /proc/scsi/scsi 2>/dev/null || true
for sr in /sys/class/block/sr*; do
    [ -e "$sr" ] || continue
    echo "${sr##*/}:"
    for field in vendor model rev type; do
        value="$sr/device/$field"
        [ -r "$value" ] && printf '  %-7s %s\n' "$field" "$(cat "$value")"
    done
    [ -r "$sr/device/uevent" ] && sed 's/^/  /' "$sr/device/uevent"
    usbdev=$(readlink -f "$sr/device")
    while [ "$usbdev" != / ] && [ ! -r "$usbdev/idVendor" ]; do
        usbdev=${usbdev%/*}
    done
    if [ -n "$usbdev" ] && [ -r "$usbdev/idVendor" ]; then
        printf '  usb-id  %s:%s\n' "$(cat "$usbdev/idVendor")" \
            "$(cat "$usbdev/idProduct")"
        for field in manufacturer product serial; do
            [ -r "$usbdev/$field" ] && printf '  usb-%-12s %s\n' \
                "$field" "$(cat "$usbdev/$field")"
        done
    fi
done
if [ -e /dev/sr0 ]; then
    echo "--- optical status ---"
    optical-control status /dev/sr0 || true
fi
dmesg | tail -n 100
