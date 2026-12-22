#!/bin/sh
# Development service; no real audio enabled by default. Fail closed on cleanup.
set -eu
root=/persist/app
if [ -r /run/radio4g-app-root ]; then
    root=$(cat /run/radio4g-app-root)
    case "$root" in /persist/bundles/camera-*/app|/persist/bundles/p4-*/app) ;; *) exit 1;; esac
fi
lock=/run/radio4g-ui.lock
safe() {
    if [ -x /usr/bin/radio4g-browser-launch ]; then
        /usr/bin/radio4g-browser-launch --idle || return 1
    fi
    [ ! -e /run/cellular/owned ] || return 1
    ! pidof pppd >/dev/null 2>&1 || return 1
    [ "$(cat /proc/sys/kernel/tainted)" = 0 ] || return 1
    [ "$(pidof boardctl | wc -w)" -eq 1 ] || return 1
    grep -Eq 'ram-amp_unmute.*out lo' /sys/kernel/debug/gpio || return 1
    grep -Eq 'ram-amp_fault.*out hi' /sys/kernel/debug/gpio || return 1
    grep -Eq 'ram-amp_power.*out lo' /sys/kernel/debug/gpio || return 1
    grep -Eq 'ram-dab_power.*out lo' /sys/kernel/debug/gpio || return 1
    ! pidof aplay >/dev/null 2>&1 || return 1
}
verify() { (cd "$1" && sha256sum -c SHA256SUMS); }
compatible() {
    if [ -x /usr/bin/radio4g-browser-launch ]; then
        [ "$("$1" --browser-api)" = radio4g-browser-v2 ] || return 1
    fi
    [ "$("$1" --camera-api)" = radio4g-camera-v1 ] || return 1
    # Older dedicated Camera bundles retain their original API-only contract.
    [ -e /etc/radio4g-device-identity ] || return 0
    identity=$(cat /etc/radio4g-device-identity) || return 1
    case "$identity" in 'radio4g-device-v1 '*) ;; *) return 1;; esac
    [ "$(radio4g-camera --device-identity)" = "$identity" ] || return 1
    [ "$(radio4g-microphone --device-identity)" = "$identity" ] || return 1
    [ "$("$1" --device-identity)" = "$identity" ]
}
# A single durable record describes both possible pairs. current is the
# commit point. Keep the last record on RO storage until the next operation.
journal=$root/selection.v1
readonly_mount() {
    mount | grep -q '^/dev/mmcblk2p10 on /persist type ext4 (ro,'
}
finish_readonly() {
    rc=0
    radio4g-recover sync-app || rc=1
    mount -o remount,ro /persist || rc=1
    readonly_mount || rc=1
    if [ "$rc" != 0 ]; then
        echo 'OTA uncertain: sync or read-only remount failed' >&2
        return 1
    fi
}
begin_write() {
    readonly_mount
    radio4g-recover sync-app
    mount -o remount,rw /persist
    trap 'finish_readonly || exit 1' EXIT
}
end_write() {
    trap - EXIT
    finish_readonly
}
check_release() {
    case "$1" in releases/*) ;; *) return 1;; esac
    digest=${1#releases/}
    case "$digest" in *[!0-9a-f]*) return 1;; esac
    [ "${#digest}" -eq 64 ]
    [ ! -L "$root/$1" ] && [ ! -L "$root/$1/radio4g-ui" ] || return 1
    verify "$root/$1"
    echo "$digest  $root/$1/radio4g-ui" | sha256sum -c -
}
previous_ref() {
    if [ -L "$root/previous" ]; then readlink "$root/previous"
    elif [ ! -e "$root/previous" ]; then echo -
    else return 1
    fi
}
replace_link() {
    if [ "$2" = - ]; then
        [ "$1" = previous ]
        rm -f "$root/previous"
    else
        ln -sfn "$2" "$root/$1.new"
        mv -Tf "$root/$1.new" "$root/$1"
    fi
    radio4g-recover sync-app
}
record_selection() {
    body="v1 $root $1 $old $prior $next"
    sum=$(printf '%s\n' "$body" | sha256sum)
    tmp=$(mktemp "$root/.selection.XXXXXX")
    printf '%s %s\n' "$body" "${sum%% *}" > "$tmp"
    radio4g-recover sync-app
    mv -Tf "$tmp" "$journal"
    radio4g-recover sync-app
}
recover_selection() {
    [ ! -L "$journal" ]
    [ -e "$journal" ] || return 0
    [ -f "$journal" ]
    read -r schema slot op before backup after checksum < "$journal"
    [ "$schema" = v1 ] && [ "$slot" = "$root" ] || return 1
    case "$op" in update) ;; rollback) [ "$backup" = "$after" ];; *) return 1;; esac
    body="v1 $slot $op $before $backup $after"
    sum=$(printf '%s\n' "$body" | sha256sum)
    [ "${sum%% *}" = "$checksum" ]
    printf '%s %s\n' "$body" "$checksum" | cmp - "$journal"
    [ "$before" != "$after" ]
    actual=$(readlink "$root/current")
    observed=$(previous_ref)
    if [ "$actual" = "$before" ]; then expected=$backup
    elif [ "$actual" = "$after" ]; then expected=$before
    else echo 'Selection journal disagrees with current' >&2; return 1
    fi
    check_release "$actual"
    if [ -x /usr/bin/radio4g-camera-service ]; then compatible "$root/$actual/radio4g-ui"; fi
    if [ "$observed" = "$expected" ]; then return 0; fi
    [ "$observed" = "$before" ] || [ "$observed" = "$backup" ] || return 1
    if [ "$expected" != - ]; then
        check_release "$expected"
        if [ -x /usr/bin/radio4g-camera-service ]; then compatible "$root/$expected/radio4g-ui"; fi
    fi
    begin_write
    replace_link previous "$expected"
    end_write
    [ "$(previous_ref)" = "$expected" ]
}
lock_manager() {
    exec 9>/run/radio4g-selection.lock
    flock -n 9
}
lock_data() {
    exec 7</persist
    exec 8>/run/radio4g-data.lock
    flock -n 8
    readonly_mount
    [ ! -L "$root" ] && [ ! -L "$root/releases" ] || return 1
}
select_release() {
    record_selection "$1"
    replace_link previous "$old"
    replace_link current "$next"
    [ "$(readlink "$root/current")" = "$next" ]
    [ "$(previous_ref)" = "$old" ]
    end_write
}
case "${1:-}" in
start)
    lock_manager
    safe
    [ ! -e "$lock" ]
    lock_data
    recover_selection
    exec 7<&- 8>&-
    verify "$root/current"
    if [ -x /usr/bin/radio4g-browser-runtime ]; then
        [ "$("$root/current/radio4g-ui" --browser-api)" = radio4g-browser-v2 ]
        # Optional runtime failure must not prevent local radio use. Preserve
        # startup diagnostics in RAM; the launcher requires this verified mount.
        if /usr/bin/radio4g-browser-runtime start 9>&- > /run/radio4g-browser-runtime.log 2>&1; then
            echo 'BROWSER_RUNTIME_START confirmed=1'
        else
            echo 'BROWSER_RUNTIME_START confirmed=0'
        fi
    fi
    if [ -x /usr/bin/radio4g-camera-service ]; then
        compatible "$root/current/radio4g-ui"
        if mount | grep -q '^/dev/mmcblk2p4 on /data type ext4 (ro,' &&
           [ -d /data/radio4g/v1/camera ] && radio4g-camera-service start --persistent 9>&-; then
            export RADIO_CAMERA_C2=1
        else
            export RADIO_CAMERA_UNAVAILABLE=1
            echo 'RADIO4G_CAMERA_STORAGE unavailable: p4 media not ready' >/dev/console 2>/dev/null || :
        fi
    fi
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
    exec 9>&-
    if ! RADIO_BT_START_CONTEXT=app-start RADIO_U21_RUNNER="$root/current/radio4g-ui" /usr/bin/radio4g-bluetooth start > /run/radio4g-bluetooth-start.log 2>&1; then
        echo 'U27_BLUETOOTH_START failed=1; UI continues without reconnect' >/dev/console 2>/dev/null || :
    fi
    rm -f /run/radio4g-app.clean /run/radio4g-app.error
    # Keep a bounded tail of the preceding session for post-restart diagnosis.
    if [ -f /run/radio4g-ui.log ] && [ ! -L /run/radio4g-ui.log ]; then
        if tail -c 65536 /run/radio4g-ui.log > /run/radio4g-ui.previous.log; then
            chmod 600 /run/radio4g-ui.previous.log || :
        fi
    fi
    # A separate shell owns wait(), exit status, and the cleanup receipt.
    (
        set +e
        "$root/current/radio4g-ui" /dev/fb0 "$touchdev" persistent > /run/radio4g-ui.log 2>&1 &
        child=$!
        echo "$child" > "$lock/pid"
        wait "$child"
        result=$?
        if [ "$result" -eq 0 ] && grep -q 'UI_AUDIO_CLEANUP release_confirmed=1' /run/radio4g-ui.log && safe; then
            shutdown_requested=0
            if grep -q '^UI_SHUTDOWN_REQUEST cleanup=confirmed$' /run/radio4g-ui.log; then shutdown_requested=1; fi
            touch /run/radio4g-app.clean
            rm -f "$lock/pid"
            rmdir "$lock"
            if [ "$shutdown_requested" -eq 1 ]; then
                echo 'U24_SHUTDOWN UI cleanup and GPIO confirmed' >/dev/console 2>/dev/null || :
                grep -E 'UI_SHUTDOWN_REQUEST|UI_AUDIO_CLEANUP|UI_BLUETOOTH_CLEANUP|UI_CONTROLS_CLEANUP' /run/radio4g-ui.log | tail -4 >/dev/console 2>/dev/null || :
                # Preserve the discriminating lifecycle evidence before halt
                # discards /run. No names, addresses or recorded audio here.
                grep -E '^(MIC_JOB|MIC_SAVE_RESULT|DAB_RF_|DAB_ENUM_COMPLETE)' /run/radio4g-ui.log | tail -100 >/dev/console 2>/dev/null || :
                grep -E 'ram-(dab_power|amp_power|amp_fault|amp_unmute)' /sys/kernel/debug/gpio >/dev/console 2>/dev/null || :
                echo "U24_TAINTED $(cat /proc/sys/kernel/tainted)" >/dev/console 2>/dev/null || :
                if "$0" shutdown; then
                    echo 'U24_SHUTDOWN storage unmounted; Linux halt requested. Remove power only after halt.' >/dev/console 2>/dev/null || :
                    # The board's J43-48 to LTC2955 KILL path depends on the
                    # fitted R381 and the SoM pin mapping. Keep this final
                    # hardware action inactive until both are qualified.
                    if [ -r /run/radio4g-kill-power-enable ] &&
                       [ "$(cat /run/radio4g-kill-power-enable)" = 'armed-v1' ] &&
                       [ -x /usr/bin/radio4g-kill-power ]; then
                        echo 'U24_KILL_POWER request after storage unmounted' >/dev/console 2>/dev/null || :
                        if ! /usr/bin/radio4g-kill-power --request; then
                            echo 'U24_KILL_POWER request failed; physical off unqualified' >/dev/console 2>/dev/null || :
                        fi
                    else
                        echo 'U24_KILL_POWER unavailable; physical off unqualified' >/dev/console 2>/dev/null || :
                    fi
                    sleep 2
                    exec poweroff -f
                fi
                echo 'U24_SHUTDOWN_ABORT storage check failed; Linux remains running' >/dev/console 2>/dev/null || :
            fi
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
        i=0; exited=0
        expected=$(readlink -f "$root/current/radio4g-ui")
        while [ -e "$lock" ] && [ "$i" -lt 3600 ]; do
            # The service deliberately retains its lock on failed cleanup.
            # Once the child is gone, waiting six minutes cannot release it.
            # Allow wait()/safe() in the parent to publish a delayed receipt.
            observed=$(readlink /proc/"$pid"/exe 2>/dev/null || :)
            if [ "$observed" != "$expected" ]; then
                exited=$((exited+1))
                if [ "$exited" -ge 20 ]; then
                    echo 'Cleanup incomplete: process exited; lock retained, update refused'
                    exit 1
                fi
            else
                exited=0
            fi
            sleep 0.1; i=$((i+1))
        done
        [ ! -e "$lock" ] || { echo 'Cleanup incomplete; update refused'; exit 1; }
        [ -f /run/radio4g-app.clean ]
    fi
    safe
    if [ -x /usr/bin/radio4g-camera-service ]; then radio4g-camera-service idle; fi
    ;;
update|rollback)
    lock_manager
    if [ "$1" = update ]; then
        file=${2:?RAM executable required}; hash=${3:?SHA256 required}
        case "$file" in /tmp/*) ;; *) exit 1;; esac
        case "$hash" in *[!a-f0-9]*|'') exit 1;; esac
        [ "${#hash}" -eq 64 ]
        echo "$hash  $file" | sha256sum -c -
        if [ -x /usr/bin/radio4g-camera-service ]; then compatible "$file"; fi
    fi
    "$0" stop
    lock_data
    recover_selection
    old=$(readlink "$root/current")
    prior=$(previous_ref)
    check_release "$old"
    if [ "$prior" != - ]; then check_release "$prior"; fi
    if [ "$1" = rollback ]; then
        [ "$prior" != - ] && [ "$prior" != "$old" ] || {
            echo 'No distinct rollback release' >&2; exit 1;
        }
        next=$prior
        if [ -x /usr/bin/radio4g-camera-service ]; then compatible "$root/$next/radio4g-ui"; fi
    else
        next=releases/$hash
        [ "$old" != "$next" ] || exit 0
        [ ! -L "$root/$next" ]
    fi
    need=1024
    if [ ! -e "$root/$next" ]; then
        need=$((need + $(wc -c < "$file") / 1024 + 1))
    fi
    available=$(df -k /persist | tail -1 | awk '{print $4}')
    [ "$available" -ge "$need" ]
    begin_write
    if [ ! -e "$root/$next" ]; then
        stage="$root/releases/.$hash.staging"
        [ ! -L "$stage" ]
        mkdir -p "$stage"
        rm -f "$stage/radio4g-ui" "$stage/SHA256SUMS"
        cp "$file" "$stage/radio4g-ui"
        echo "$hash  radio4g-ui" > "$stage/SHA256SUMS"
        verify "$stage"
        chmod 755 "$stage/radio4g-ui"
        mv -T "$stage" "$root/$next"
    fi
    check_release "$next"
    select_release "$1"
    ;;
shutdown)
    lock_manager
    # Never pin a persistent volume with this service's own working directory.
    cd /
    # Reconnect is a system-owned worker, outside UI cleanup. Its owner must
    # cancel and reap the p10 helper before any persistent volume is unmounted.
    if [ -x /usr/bin/radio4g-bluetooth ]; then
        /usr/bin/radio4g-bluetooth quiesce
        grep -E '^(BT_HELPER_RESULT|U27_RECONNECT)' /run/radio4g-bluetooth/reconnect.status | tail -12 >/dev/console 2>/dev/null || :
        echo 'BT_RECONNECT_RELEASE confirmed=1' >/dev/console 2>/dev/null || :
    fi
    "$0" stop
    safe
    if [ -x /usr/bin/radio4g-camera-service ]; then radio4g-camera-service finish; fi
    # The global squashfs mount retains a p10 backing file after Browser exits.
    # Stop must prove idle and unmount normally; never use lazy/forced unmount.
    if [ -x /usr/bin/radio4g-browser-runtime ]; then
        /usr/bin/radio4g-browser-runtime stop
    fi
    mount | grep -q ' /persist type ext4 (ro,'
    if mount | grep -q ' /data type ext4 '; then
        mount | grep -q ' /data type ext4 (ro,' || { echo 'p4 still writable; halt refused'; exit 1; }
        sync
        umount /data
        ! mount | grep -q ' /data '
        echo 'RADIO4G_MEDIA_P4_UNMOUNTED' >/dev/console 2>/dev/null || :
    fi
    mount | grep ' /persist ' >/dev/console 2>/dev/null || :
    sync
    echo 'U24_SYNC_COMPLETE' >/dev/console 2>/dev/null || :
    umount /persist
    ! mount | grep -q ' /persist '
    echo 'U24_STORAGE_UNMOUNTED: safe to halt Linux'
    echo 'U24_STORAGE_UNMOUNTED: safe to halt Linux' >/dev/console 2>/dev/null || :
    ;;
*) echo 'Usage: radio4g-app start|stop|update /tmp/FILE SHA256|rollback|shutdown'; exit 2;;
esac
