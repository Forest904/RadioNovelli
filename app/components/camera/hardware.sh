#!/bin/sh
# Camera service only. Frozen RAM scripts are deliberately separate.
set -eu
state=/run/radio4g-camera-state
mkdir -p "$state"
taint() { [ "$(cat /proc/sys/kernel/tainted)" = 0 ]; }
rails() {
    awk '/^gpiochip/ { bank=$0 }
    /gpio-8 .*regulator-radio4g-ca.*out lo/ && bank ~ /209c000.gpio/ { a=1 }
    /gpio-14 .*regulator-radio4g-ca.*out lo/ && bank ~ /20a8000.gpio/ { b=1 }
    END { exit !(a && b) }' /sys/kernel/debug/gpio
    # Open regulator handles remain valid while the sensor stays bound.
    awk '$1=="radio4g_camera_3v3" {a=($2==0)}
         $1=="radio4g_camera_5v" {b=($2==0)} END {exit !(a && b)}' /sys/kernel/debug/regulator/regulator_summary
}
idle() {
    i=0
    while [ "$i" -lt 40 ]; do
        if rails && taint; then
            if [ ! -L /sys/bus/i2c/drivers/ov5640/0-003c ] ||
               [ "$(cat /sys/bus/i2c/devices/0-003c/power/runtime_status)" = suspended ]; then
                if awk '$1=="cko" {seen=1; good=($2==0 && $3==0)} END {exit !(seen && good)}' /sys/kernel/debug/clk/clk_summary; then
                    echo CAMERA_IDLE_SAFE; return 0
                fi
            fi
        fi
        sleep 0.1; i=$((i+1))
    done
    echo 'CAMERA_IDLE_UNCONFIRMED' >&2; return 1
}
audit_csi() {
    # init_interface reads back before set_dest adds the 0x04000000 field.
    dmesg | grep 'CSI_HREF_FIXED' | tail -1 | grep -q 'expected=00008a02 actual=00008a02'
    sens_conf=$(dmesg | grep 'CSI_SENS_CONF:' | tail -1 || true)
    if [ -n "$sens_conf" ]; then
        printf '%s\n' "$sens_conf" | grep -Eq 'CSI_SENS_CONF:[[:space:]]+04008a02$'
        printf 'csi_sens_conf_audit=04008a02\n' >> "$state/controls"
    else
        printf 'csi_sens_conf_audit=unavailable; href_readback=00008a02\n' >> "$state/controls"
    fi
}
graph() {
    media=
    for m in /dev/media*; do
        [ -e "$m" ] || continue
        topology=$(media-ctl -d "$m" -p) || continue
        case "$topology" in
            *'ov5640 '*) [ -z "$media" ] || return 1
                media=$m
                selected_topology=$topology
                ;;
        esac
    done
    [ -n "$media" ]
    sensor=$(printf '%s\n' "$selected_topology" | sed -n 's/.*entity [0-9][0-9]*: \(ov5640 [^(]*\) (.*/\1/p' | head -n 1)
    [ -n "$sensor" ]
    subdev=$(media-ctl -d "$media" -e "$sensor")
    video=$(media-ctl -d "$media" -e 'ipu1_csi0 capture')
    [ -c "$subdev" ] && [ -c "$video" ]
}
case "${1:-}" in
idle) idle;;
finish)
    # Claim the final cleanup before touching the graph, even if interrupted.
    if [ -e "$state/final" ]; then
        ! grep -q '^ov5640 ' /proc/modules && idle
        exit $?
    fi
    : > "$state/final"
    if [ -L /sys/bus/i2c/drivers/ov5640/0-003c ]; then
        printf '0-003c\n' > /sys/bus/i2c/drivers/ov5640/unbind
    fi
    if grep -q '^ov5640 ' /proc/modules; then rmmod ov5640; fi
    ! grep -q '^ov5640 ' /proc/modules
    idle
    ;;
verify-preview)
    taint
    video=$(cat "$state/preview.video")
    case "$video" in /dev/video[0-9]*) ;; *) exit 1 ;; esac
    cp "$state/controls.preview" "$state/controls"
    v4l2-ctl -d "$video" --get-fmt-video >> "$state/controls"
    audit_csi
    ;;
capture|preview)
    action=$1
    pattern=${2:?}; case "$pattern" in 0|1) ;; *) exit 2;; esac
    [ "$action" != preview ] || [ "$pattern" = 0 ]
    [ ! -e "$state/final" ]; taint
    # C1 and C2 stop audio and scan before capture; independently verify GPIOs.
    grep -Eq 'ram-amp_power.*out lo' /sys/kernel/debug/gpio
    grep -Eq 'ram-amp_unmute.*out lo' /sys/kernel/debug/gpio
    grep -Eq 'ram-dab_power.*out lo' /sys/kernel/debug/gpio
    if [ ! -e "$state/bind" ]; then
        rails
        ! grep -q '^ov5640 ' /proc/modules
        : > "$state/bind"
        insmod /modules/ov5640.ko
        sleep 1
        [ -L /sys/bus/i2c/drivers/ov5640/0-003c ]
    fi
    graph
    # Reconfigure the existing graph. No unbind, rmmod or second insmod.
    media-ctl -d "$media" -l "'$sensor':0 -> 'ipu1_csi0_mux':4[1]"
    media-ctl -d "$media" -l "'ipu1_csi0_mux':5 -> 'ipu1_csi0':0[1]"
    media-ctl -d "$media" -l "'ipu1_csi0':2 -> 'ipu1_csi0 capture':0[1]"
    media-ctl -d "$media" -V "'$sensor':0 [fmt:UYVY8_2X8/640x480 field:none]"
    media-ctl -d "$media" -V "'ipu1_csi0_mux':5 [fmt:UYVY8_2X8/640x480 field:none]"
    media-ctl -d "$media" -V "'ipu1_csi0':2 [fmt:AYUV32/640x480 field:none]"
    restore() { v4l2-ctl -d "$subdev" --set-ctrl=test_pattern=0; }
    trap restore EXIT
    v4l2-ctl -d "$subdev" --set-ctrl=test_pattern="$pattern"
    if [ "$action" = preview ]; then
        # The daemon clears stale files before fork. Never erase a stop that
        # arrived while bind/graph setup was in progress.
        printf 'capture_source=preview\n' > "$state/controls.preview"
        v4l2-ctl -d "$subdev" --list-ctrls >> "$state/controls.preview"
        printf '%s\n' "$video" > "$state/preview.video"
        radio4g-camera-preview "$video" "$state/preview.stop"
        rm -f "$state/preview.rgb" "$state/preview.tmp" "$state/preview.stop"
        restore; trap - EXIT
        idle
        exit 0
    fi
    v4l2-ctl -d "$subdev" --list-ctrls > "$state/controls"
    printf 'stream_start_uptime=' >> "$state/controls"
    cut -d ' ' -f 1 /proc/uptime >> "$state/controls"
    rm -f "$state/frames" "$state/first.uyvy" "$state/last.uyvy"
    v4l2-ctl -d "$video" --set-fmt-video=width=640,height=480,pixelformat=UYVY \
        --stream-mmap=4 --stream-count=10 --stream-to="$state/frames"
    [ "$(wc -c < "$state/frames")" -eq 6144000 ]
    printf 'stream_end_uptime=' >> "$state/controls"
    cut -d ' ' -f 1 /proc/uptime >> "$state/controls"
    v4l2-ctl -d "$video" --get-fmt-video >> "$state/controls"
    audit_csi
    dd if="$state/frames" of="$state/first.uyvy" bs=614400 count=1 2>/dev/null
    dd if="$state/frames" of="$state/last.uyvy" bs=614400 skip=9 count=1 2>/dev/null
    rm "$state/frames"
    restore; trap - EXIT
    idle
    ;;
*) exit 2;;
esac
