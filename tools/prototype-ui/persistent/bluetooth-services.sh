#!/bin/sh
# U27 service owner. BlueZ runs in RAM; versioned bond snapshots live on p10.
# No unbind/rebind, rfkill, module removal, audio playback or Wi-Fi commands.
set -eu
root=/run/radio4g-bluetooth
# The installed BusyBox has no timeout applet. U21 provides a bounded
# posix_spawn/waitpid runner in the separately updated executable.
timeout() { "${RADIO_U21_RUNNER:-/persist/app/current/radio4g-ui}" --bt-run "$@"; }
owned() {
    [ -r "$root/$1.pid" ] && [ -r "$root/$1.start" ] || return 1
    pid=$(cat "$root/$1.pid")
    case "$pid" in ''|*[!0-9]*) return 1;; esac
    [ -r "/proc/$pid/stat" ] || return 1
    [ "$(awk '{print $22}' /proc/"$pid"/stat)" = "$(cat "$root/$1.start")" ] || return 1
    [ "$(readlink /proc/"$pid"/exe)" = "/usr/bin/$1" ] || return 1
    [ "$(pidof "$1" 2>/dev/null || true)" = "$pid" ]
}
record() {
    echo "$2" > "$root/$1.pid"
    awk '{print $22}' /proc/"$2"/stat > "$root/$1.start"
}
wait_service() {
    n=0
    while [ "$n" -lt 30 ]; do
        if owned "$1" && timeout 3 "$2" "$3" > "$root/$1.status" 2>&1; then return 0; fi
        sleep 0.1; n=$((n+1))
    done
    return 1
}
trace() { echo "U27_BT_STAGE uptime=$(cut -d ' ' -f1 /proc/uptime) $*"; }
case "${1:-}" in
start)
    [ "$(cat /proc/sys/kernel/tainted)" = 0 ]
    [ -d /sys/class/bluetooth/hci0 ] || { echo 'hci0 absent: POR required after unbind; no rebind attempted'; exit 1; }
    mkdir -p "$root"
    mkdir "$root/lock" || { echo 'Another service operation or incomplete lock'; exit 1; }
    trap 'rmdir "$root/lock"' EXIT
    [ ! -e "$root/reconnect.active" ] || { echo 'Reconnect owner still active'; exit 1; }
    # Quiesce inhibits automatic reconnect for the rest of this boot. Manual
    # UI Connect remains available; a concurrent start cannot undo shutdown.
    trace "stage=start context=${RADIO_BT_START_CONTEXT:-manual}"
    # Reject an existing Bluetooth stack whose endpoint configuration we do not own.
    for service in bluetoothd bluealsa; do
        if [ -n "$(pidof "$service" 2>/dev/null || true)" ]; then
            owned "$service" || { echo "Unowned $service: inspect configuration, do not replace it"; exit 1; }
        fi
    done
    mkdir -p /run/dbus /var/lib/dbus /var/lib/bluetooth /var/lib/bluealsa
    if [ -z "$(pidof bluetoothd 2>/dev/null || true)" ]; then
        /usr/bin/radio4g-data restore
    fi
    if [ ! -S /run/dbus/system_bus_socket ]; then
        [ -z "$(pidof dbus-daemon 2>/dev/null || true)" ] || { echo 'Bus process without ready socket'; exit 1; }
        # Fresh boots can reach this point before the kernel CRNG is ready.
        # Keep each attempt bounded, then require a completed machine ID.
        attempt=0
        while [ ! -s /var/lib/dbus/machine-id ] && [ "$attempt" -lt 4 ]; do
            timeout 8 dbus-uuidgen --ensure=/var/lib/dbus/machine-id || :
            attempt=$((attempt+1))
            [ -s /var/lib/dbus/machine-id ] || sleep 2
        done
        [ -s /var/lib/dbus/machine-id ] || { echo 'D-Bus machine ID unavailable'; exit 1; }
        timeout 5 dbus-daemon --config-file=/etc/dbus-1/dbus-radio4g.conf --fork --print-pid > "$root/dbus-daemon.pid"
        record dbus-daemon "$(cat "$root/dbus-daemon.pid")"
    fi
    # The bus is shared infrastructure, retained even when this helper started it.
    if ! owned bluetoothd; then
        bluetoothd --nodetach </dev/null > "$root/bluetoothd.log" 2>&1 &
        record bluetoothd "$!"
    fi
    wait_service bluetoothd bluetoothctl show
    timeout 8 btmgmt --index 0 power on
    sleep 2
    timeout 5 btmgmt --index 0 bondable on
    timeout 5 btmgmt --index 0 info > "$root/controller.status"
    grep -Eq 'current settings:.*(^|[[:space:]])bondable([[:space:]]|$)' "$root/controller.status"
    # The controller and restored bonds can still be settling after btmgmt.
    # A cold-boot BlueALSA launch has exited during this interval, while a
    # later launch in the same boot succeeded. Keep the delay bounded.
    if ! owned bluealsa; then
        trace 'stage=bluealsa-settle seconds=20'
        sleep 20
    fi
    # Retry only an exited owned instance; never replace a running service.
    ready=0
    for attempt in 1 2 3; do
        if ! owned bluealsa; then
            [ -z "$(pidof bluealsa 2>/dev/null || true)" ] || { echo 'Unowned bluealsa'; exit 1; }
            echo "BlueALSA launch attempt=$attempt uptime=$(cut -d. -f1 /proc/uptime)" >> "$root/bluealsa-attempts.log"
            bluealsa -p a2dp-source </dev/null >> "$root/bluealsa.log" 2>&1 &
            launched=$!
            # An early exit may precede /proc sampling; keep it in the retry
            # path instead of letting set -e abort the entire boot attempt.
            record bluealsa "$launched" || :
            trace "stage=bluealsa-launch attempt=$attempt pid=$launched"
        fi
        if wait_service bluealsa bluealsa-cli status; then ready=1; break; fi
        owned bluealsa && { echo 'BlueALSA running but not ready'; exit 1; }
        [ -z "$(pidof bluealsa 2>/dev/null || true)" ] || { echo 'BlueALSA ownership changed; inspect before retry'; exit 1; }
        if [ -n "${launched:-}" ]; then
            result=0; wait "$launched" || result=$?
            trace "stage=bluealsa-exit attempt=$attempt status=$result"
        fi
        echo "BlueALSA exited attempt=$attempt uptime=$(cut -d. -f1 /proc/uptime)" >> "$root/bluealsa-attempts.log"
        sleep 2
    done
    [ "$ready" = 1 ] || { echo 'BlueALSA unavailable after retries'; exit 1; }
    trace 'stage=ready'
    preferred=$(/usr/bin/radio4g-data preferred || true)
    if [ -n "$preferred" ] && [ ! -e "$root/reconnect.cancel" ]; then
        # Headphones may still be booting when BlueZ becomes ready. Retry in
        # the background without delaying Home or starting an audio player.
        # Publish ownership before launch, under the service lock. Only the
        # parent shell that waited for every helper may remove this marker.
        mkdir "$root/reconnect.active"
        (
            trap - EXIT
            export RADIO_BT_CANCEL_FILE="$root/reconnect.cancel"
            reconnect_command() {
                [ ! -e "$RADIO_BT_CANCEL_FILE" ] || return 124
                rc=0; timeout "$@" || rc=$?
                # Unknown exit / failed reaping retains ownership permanently.
                case "$rc" in 125|12[6-9]|1[3-9][0-9]|2[0-9][0-9]) exit 1;; esac
                return "$rc"
            }
            : > "$root/reconnect.status"
            for attempt in 1 2 3 4; do
                [ ! -e "$RADIO_BT_CANCEL_FILE" ] || break
                if reconnect_command 15 bluetoothctl --timeout 12 connect "$preferred" >> "$root/reconnect.status" 2>&1 &&
                   reconnect_command 4 bluetoothctl info "$preferred" > "$root/reconnect.info" 2>&1 &&
                   grep -q 'Connected: yes' "$root/reconnect.info"; then
                    echo "U27_RECONNECT attempt=$attempt result=connected" >> "$root/reconnect.status"
                    break
                fi
                echo "U27_RECONNECT attempt=$attempt result=retry" >> "$root/reconnect.status"
                tick=0
                while [ "$tick" -lt 80 ] && [ ! -e "$RADIO_BT_CANCEL_FILE" ]; do
                    sleep 0.1; tick=$((tick+1))
                done
            done
            echo 'U27_RECONNECT release_confirmed=1' >> "$root/reconnect.status"
            rmdir "$root/reconnect.active"
        ) </dev/null &
    fi
    echo 'U27_SERVICES_READY source_only=1 bonds=p10-snapshot lifetime=boot no_audio=1'
    ;;
quiesce)
    mkdir -p "$root"
    mkdir "$root/lock" || { echo 'Service operation active; quiesce refused'; exit 1; }
    trap 'rmdir "$root/lock"' EXIT
    : > "$root/reconnect.cancel"
    n=0
    while [ -e "$root/reconnect.active" ] && [ "$n" -lt 60 ]; do
        sleep 0.1; n=$((n+1))
    done
    [ ! -e "$root/reconnect.active" ] || { echo 'BT_RECONNECT_RELEASE confirmed=0'; exit 1; }
    echo 'BT_RECONNECT_RELEASE confirmed=1 bonds=preserved'
    ;;
status)
    owned bluetoothd
    owned bluealsa
    timeout 3 bluetoothctl show
    timeout 3 bluealsa-cli status
    ;;
stop)
    # Operator-only operation, never invoked by app navigation/update/cleanup.
    [ ! -e /run/radio4g-ui.lock ] || { echo 'Stop the UI first'; exit 1; }
    owned bluetoothd
    owned bluealsa
    mkdir "$root/lock"
    trap 'rmdir "$root/lock"' EXIT
    timeout 5 bluetoothctl --timeout 3 devices Connected > "$root/connected.status"
    if grep -q '^Device ' "$root/connected.status"; then
        echo 'Connections remain: disconnect only authorized devices; stop refused'; exit 1
    fi
    for service in bluealsa bluetoothd; do
        owned "$service"
        kill -TERM "$(cat "$root/$service.pid")"
        n=0
        while owned "$service" && [ "$n" -lt 30 ]; do sleep 0.1; n=$((n+1)); done
        if owned "$service"; then echo "Cleanup unconfirmed: $service"; exit 1; fi
        rm -f "$root/$service.pid" "$root/$service.start"
    done
    echo 'U21_SERVICES_STOPPED bonds=preserved bus=retained hci=bound wifi=untouched'
    ;;
*) echo 'Usage: bluetooth-services.sh start|status|quiesce|stop'; exit 2;;
esac
