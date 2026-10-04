#!/bin/sh
# RAM launch; real FM requires an explicit --fm-real argument.
set -eu
duration=${1:-180}
case "$duration" in ''|*[!0-9]*) echo 'duration must be 1..600' >&2; exit 2;; esac
[ "$duration" -ge 1 ] && [ "$duration" -le 600 ] || exit 2
mode=${2:-}
case "$mode" in ''|--touch-probe|--fm-real) ;; *) exit 2;; esac
[ -p /run/board.fifo ] || { echo 'Safety controller missing' >&2; exit 1; }
if [ "$mode" = --fm-real ]; then
    [ "$(pidof boardctl | wc -w)" -eq 1 ] || { echo 'Expected one boardctl owner' >&2; exit 1; }
    [ "$(cat /proc/sys/kernel/tainted)" = 0 ] || { echo 'Kernel tainted' >&2; exit 1; }
    command -v tinymix >/dev/null || { echo 'Validated TinyALSA mixer missing' >&2; exit 1; }
fi
if grep -q '/dev/mmcblk' /proc/mounts; then
    echo 'U05 requires internal storage unmounted' >&2
    exit 1
fi
touch=
for entry in /sys/class/input/event*; do
    [ -r "$entry/device/name" ] || continue
    case "$(cat "$entry/device/name")" in
        *ft5x06*)
            [ -z "$touch" ] || { echo 'Ambiguous touch device' >&2; exit 1; }
            touch=/dev/input/${entry##*/};;
    esac
done
[ -n "$touch" ] || { echo 'Validated ft5x06 input not found' >&2; exit 1; }
backlight=
for entry in /sys/class/backlight/*; do
    [ -r "$entry/brightness" ] || continue
    [ -z "$backlight" ] || { echo 'Ambiguous backlight' >&2; exit 1; }
    backlight=$entry/brightness
done
[ -n "$backlight" ] || { echo 'Backlight missing' >&2; exit 1; }
previous=$(cat "$backlight")
mkdir /run/radio4g-ui.lock || { echo 'UI already active or lock requires inspection' >&2; exit 1; }
child=
cleanup() {
    if [ -n "$child" ]; then
        kill -TERM "$child" 2>/dev/null || true
        wait "$child" 2>/dev/null || true
    fi
    if [ "$mode" = --fm-real ]; then
        failsafe_error=0
        # Boardctl retains ownership; these are defensive commands after the
        # application has exited, regardless of its reported cleanup state.
        printf 'amp_unmute 0\namp_fault 1\namp_power 0\nspeaker_l 0\nspeaker_r 0\ndab_power 0\ndab_enable 0\ndab_reset_n 1\n' > /run/board.fifo || { echo 'FM_FAILSAFE FIFO_FAILED' >&2; failsafe_error=1; }
        tinymix set 'Speaker Volume' 0 0 >/dev/null 2>&1 || { echo 'FM_FAILSAFE MIXER_VOLUME_FAILED' >&2; failsafe_error=1; }
        tinymix set 'Speaker Switch' 0 0 >/dev/null 2>&1 || { echo 'FM_FAILSAFE MIXER_SWITCH_FAILED' >&2; failsafe_error=1; }
        for route in 'Left SPK Mixer INB1 Switch' 'Right SPK Mixer INB2 Switch' \
            'Left SPK Mixer Left DAC Switch' 'Right SPK Mixer Right DAC Switch'; do
            tinymix set "$route" 0 >/dev/null 2>&1 || { echo "FM_FAILSAFE MIXER_ROUTE_FAILED $route" >&2; failsafe_error=1; }
        done
        confirmed=0
        attempt=0
        while [ "$attempt" -lt 20 ]; do
            if grep -Eq 'ram-amp_unmute.*out lo' /sys/kernel/debug/gpio &&
               grep -Eq 'ram-amp_fault.*out hi' /sys/kernel/debug/gpio &&
               grep -Eq 'ram-amp_power.*out lo' /sys/kernel/debug/gpio &&
               grep -Eq 'ram-dab_power.*out lo' /sys/kernel/debug/gpio; then
                confirmed=1
                break
            fi
            attempt=$((attempt + 1))
            sleep 0.1
        done
        if [ "$confirmed" -eq 1 ]; then
            echo FM_FAILSAFE_GPIO_SAFE
        else
            echo FM_FAILSAFE_GPIO_UNCONFIRMED >&2
            failsafe_error=1
        fi
    fi
    echo "$previous" > "$backlight"
    rmdir /run/radio4g-ui.lock
    echo "UI_WRAPPER_CLEANUP brightness=$(cat "$backlight") tainted=$(cat /proc/sys/kernel/tainted)"
    if [ "$mode" = --fm-real ] && [ "$failsafe_error" -ne 0 ]; then exit 1; fi
}
trap cleanup EXIT
trap 'exit 130' INT
trap 'exit 143' TERM HUP
echo 8 > "$backlight"
if [ -n "$mode" ]; then
    /usr/bin/radio4g-ui /dev/fb0 "$touch" "$duration" "$mode" &
else
    /usr/bin/radio4g-ui /dev/fb0 "$touch" "$duration" &
fi
child=$!
result=0
wait "$child" || result=$?
child=
exit "$result"
