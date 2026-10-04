#!/bin/sh
# Development service; no real audio enabled by default. Fail closed on cleanup.
set -eu
root=/persist/app
lock=/run/radio4g-ui.lock
safe() {
    [ "$(cat /proc/sys/kernel/tainted)" = 0 ] || return 1
    [ "$(pidof boardctl | wc -w)" -eq 1 ] || return 1
    grep -Eq 'ram-amp_unmute.*out lo' /sys/kernel/debug/gpio || return 1
    grep -Eq 'ram-amp_fault.*out hi' /sys/kernel/debug/gpio || return 1
    grep -Eq 'ram-amp_power.*out lo' /sys/kernel/debug/gpio || return 1
    grep -Eq 'ram-dab_power.*out lo' /sys/kernel/debug/gpio || return 1
}
verify() { (cd "$1" && sha256sum -c SHA256SUMS); }
finish_readonly() { sync; mount -o remount,ro /persist; }
case "${1:-}" in
start)
    safe
    verify "$root/current"
    [ ! -e "$lock" ] || { echo 'UI lock exists; inspect cleanup'; exit 1; }
    touchdev=
    for entry in /sys/class/input/event*; do
        case "$(cat "$entry/device/name")" in
            *ft5x06*) [ -z "$touchdev" ]; touchdev=/dev/input/${entry##*/};;
        esac
    done
    [ -n "$touchdev" ]
    for entry in /sys/class/backlight/*/brightness; do
        [ ! -w "$entry" ] || echo 8 > "$entry"
    done
    mkdir "$lock"
    rm -f /run/radio4g-app.clean
    # A separate shell owns wait(), exit status, and the cleanup receipt.
    (
        set +e
        "$root/current/radio4g-ui" /dev/fb0 "$touchdev" persistent > /run/radio4g-ui.log 2>&1 &
        child=$!
        echo "$child" > "$lock/pid"
        wait "$child"
        result=$?
        if [ "$result" -eq 0 ] && grep -q 'UI_AUDIO_CLEANUP release_confirmed=1' /run/radio4g-ui.log && safe; then
            touch /run/radio4g-app.clean
            rm -f "$lock/pid"
            rmdir "$lock"
        else
            echo "UI cleanup failed: $result" > /run/radio4g-app.error
        fi
    ) </dev/null >/run/radio4g-service.log 2>&1 &
    ;;
stop)
    if [ -e "$lock" ]; then
        [ -r "$lock/pid" ]
        pid=$(cat "$lock/pid")
        case "$pid" in ''|*[!0-9]*) exit 1;; esac
        [ "$(readlink /proc/"$pid"/exe)" = "$(readlink -f "$root/current/radio4g-ui")" ]
        kill -TERM "$pid"
        i=0
        while [ -e "$lock" ] && [ "$i" -lt 150 ]; do sleep 0.1; i=$((i+1)); done
        [ ! -e "$lock" ] || { echo 'Cleanup incomplete; update refused'; exit 1; }
        [ -f /run/radio4g-app.clean ]
    fi
    safe
    ;;
update)
    # Input is a separately hash-verified ELF in RAM; no untrusted tar extraction.
    file=${2:?RAM executable required}; hash=${3:?SHA256 required}
    case "$file" in /tmp/*) ;; *) exit 1;; esac
    case "$hash" in *[!a-f0-9]*|'') exit 1;; esac
    [ "${#hash}" -eq 64 ]
    echo "$hash  $file" | sha256sum -c -
    "$0" stop
    mount -o remount,rw /persist
    trap finish_readonly EXIT
    old=$(readlink "$root/current")
    [ "$old" != "releases/$hash" ] || exit 0
    if [ -e "$root/releases/$hash" ]; then
        verify "$root/releases/$hash"
        echo "$hash  $root/releases/$hash/radio4g-ui" | sha256sum -c -
    else
        mkdir -p "$root/releases/$hash"
        cp "$file" "$root/releases/$hash/radio4g-ui.new"
        echo "$hash  $root/releases/$hash/radio4g-ui.new" | sha256sum -c -
        chmod 755 "$root/releases/$hash/radio4g-ui.new"
        mv "$root/releases/$hash/radio4g-ui.new" "$root/releases/$hash/radio4g-ui"
        echo "$hash  radio4g-ui" > "$root/releases/$hash/SHA256SUMS"
    fi
    verify "$root/releases/$hash"
    ln -s "$old" "$root/previous.new"
    mv -Tf "$root/previous.new" "$root/previous"
    sync
    ln -s "releases/$hash" "$root/current.new"
    mv -Tf "$root/current.new" "$root/current"
    ;;
rollback)
    "$0" stop
    verify "$root/previous"
    mount -o remount,rw /persist
    trap finish_readonly EXIT
    ln -s "$(readlink "$root/previous")" "$root/current.new"
    mv -Tf "$root/current.new" "$root/current"
    ;;
shutdown)
    "$0" stop
    safe
    sync
    umount /persist
    echo 'U28A_STORAGE_UNMOUNTED: safe to remove power'
    ;;
*) echo 'Usage: radio4g-app start|stop|update /tmp/FILE SHA256|rollback|shutdown'; exit 2;;
esac
