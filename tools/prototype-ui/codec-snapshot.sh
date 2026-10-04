#!/bin/sh
# Read-only diagnostic, suitable for the persistent development system.
set -eu
echo 'CODEC_SNAPSHOT_BEGIN'
cat /proc/asound/cards
cat /proc/sys/kernel/tainted
cat /sys/kernel/debug/gpio
for path in /sys/kernel/debug/regmap/*/name; do
    [ -f "$path" ] || continue
    echo "$path: $(cat "$path")"
done
for path in /sys/kernel/debug/regmap/*/registers; do
    case "$path" in *2-0010*|*max9808*)
        echo "$path"
        cat "$path"
        ;;
    esac
done
find /sys/kernel/debug/asoc -type f -name bias_level -exec cat '{}' ';'
find /sys/kernel/debug/asoc -path '*/dapm/*' -type f -exec sh -c 'echo "$1"; cat "$1"' sh '{}' ';'
tinymix contents
echo 'CODEC_SNAPSHOT_END'
