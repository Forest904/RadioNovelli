#!/bin/sh
# Integrated UI adapter. The frozen RAM harness remains unchanged.
set -eu
umask 077
SELF=$(CDPATH= cd -- "$(dirname -- "$0")" && pwd)
. "$SELF/cellular-common.sh"
CELLULAR_RUN=/run/cellular
export CELLULAR_RUN
mkdir -p "$CELLULAR_RUN"
chmod 700 "$CELLULAR_RUN"
action=${1:-invalid}
case "$action" in on|probe|pin|apn|connect|status|off) ;; *) exit 2;; esac
step=begin
# Only fixed event fields: never raw AT responses, PIN, APN or command lines.
# Two bounded volatile files survive UI restarts, not power loss.
event() {
    if [ -f "$CELLULAR_RUN/events.log" ] && [ "$(wc -c < "$CELLULAR_RUN/events.log")" -ge 65536 ]; then
        mv -f "$CELLULAR_RUN/events.log" "$CELLULAR_RUN/events.previous.log"
    fi
    printf 'mono_s=%s pid=%s action=%s step=%s result=%s\n' "$(cut -d ' ' -f 1 /proc/uptime)" "$$" "$action" "$step" "$1" >> "$CELLULAR_RUN/events.log"
}
trap 'rc=$?; trap - EXIT; event "$rc" || :; exit "$rc"' EXIT
event begin || :
at() { cellular-at "$(cellular_at_port)" "$@"; }
# Only an explicitly owned pppd may be signalled. Preserve ownership on failure.
ppp_owned() {
    [ -s "$CELLULAR_RUN/pppd.owner" ] || return 1
    read -r pid start extra < "$CELLULAR_RUN/pppd.owner" || return 1
    case "$pid" in ''|*[!0-9]*) return 1;; esac
    case "$start" in ''|*[!0-9]*) return 1;; esac
    [ -z "$extra" ] && [ "$pid" -gt 1 ] || return 1
    [ -r "/proc/$pid/stat" ] || return 1
    case "$(cat "/proc/$pid/comm")" in pppd|cellular-ppp) ;; *) return 1;; esac
    [ "$(awk '{print $22}' "/proc/$pid/stat")" = "$start" ]
}
link_ready() {
    step=ppp-owner
    ppp_owned || return 1
    [ "$(cat "/proc/$pid/comm")" = pppd ] || return 1
    [ "$(awk '{print $3}' "/proc/$pid/stat")" != Z ] || return 1
    event observed || :
    step=route
    [ "$(route -n | awk '$1=="0.0.0.0" {print $8}')" = ppp0 ] || return 1
    event observed || :
    step=ip
    ifconfig ppp0 | grep -q 'inet addr:' || return 1
    event observed || :
    step=dns-config
    [ -s /run/ppp/resolv.conf ] || return 1
    event observed || :
    # This observes resolver configuration, not DNS resolution or Internet.
    step=internet-unverified
    return 0
}

case "${1:-}" in
on)
    step=ownership
    # Refuse to steal a modem left active by another process or failed session.
    [ ! -e "$CELLULAR_RUN/owned" ] || exit 20
    cellular-status off || exit 20
    : > "$CELLULAR_RUN/owned"
    step=power-on
    "$SELF/cellular-power.sh" on
    step=identity
    at ATE0 8 >/dev/null
    at 'AT+CGMI' 8 | grep -qi Telit
    at 'AT+CGMM' 8 | grep -qi LE910
    ;;
probe)
    step=sim
    at ATE0 8 >/dev/null
    sim=$(at 'AT+CPIN?' 8) || exit 11
    case "$sim" in
        *'+CPIN: SIM PIN'*) [ ! -e "$CELLULAR_RUN/pin-attempted" ] || exit 15; exit 10;;
        *'+CPIN: SIM PUK'*) exit 12;;
        *'+CPIN: READY'*) ;;
        *) exit 11;;
    esac
    step=registration
    reg=$(at 'AT+CEREG?' 8) || exit 14
    status=$(printf '%s\n' "$reg" | tr -d '\r' | sed -n 's/^+CEREG: *[0-9]*, *\([0-9]*\).*$/\1/p' | tail -n 1)
    case "$status" in 1) ;; 5) exit 13;; *) exit 14;; esac
    at 'AT+COPS?' 8 | tr -d '\r' | sed -n 's/^+COPS: *[^,]*,[^,]*,"\([^"]*\)".*/\1/p' | tr -cd 'A-Za-z0-9 ._-\n' | head -c 63 > "$CELLULAR_RUN/operator"
    ;;
pin)
    step=pin-once
    # Latch survives app restarts and disconnects; one attempt per Linux boot.
    [ ! -e "$CELLULAR_RUN/pin-attempted" ] || exit 15
    IFS= read -r pin
    case "$pin" in ''|*[!0-9]*) exit 2;; esac
    [ "${#pin}" -ge 4 ] && [ "${#pin}" -le 8 ] || exit 2
    at ATE0 8 >/dev/null
    at 'AT+CPIN?' 8 | grep -q '+CPIN: SIM PIN' || exit 12
    : > "$CELLULAR_RUN/pin-attempted"
    # Never relay any modem response to the secret command.
    printf 'AT+CPIN="%s"\n' "$pin" | cellular-at "$(cellular_at_port)" - 15 >/dev/null 2>&1
    unset pin
    sleep 3
    ;;
apn)
    step=apn-validation
    IFS= read -r apn
    case "$apn" in ''|*[!A-Za-z0-9.-]*) exit 2;; esac
    [ "${#apn}" -le 100 ] || exit 2
    printf '%s\n' "$apn" > "$CELLULAR_RUN/apn"
    ;;
connect)
    step=connect-preflight
    [ -e "$CELLULAR_RUN/owned" ] && [ -s "$CELLULAR_RUN/apn" ]
    [ ! -e "$CELLULAR_RUN/pppd.owner" ] && [ ! -e "$CELLULAR_RUN/pppd.owner.new" ]
    ! ifconfig ppp0 >/dev/null 2>&1
    [ -z "$(route -n | awk '$1=="0.0.0.0" {print $8}')" ]
    "$0" probe
    at_port=$(cellular_at_port)
    data_port=$(cellular_data_port)
    [ "$at_port" != "$data_port" ]
    # Refuse multiple USB parents or guessed alternative serial compositions.
    [ "$(cellular_list_ports | awk '{print $1}' | sort -u | wc -l)" -eq 1 ]
    case "$at_port:$data_port" in /dev/ttyACM*:/dev/ttyACM*) ;; *) exit 1;; esac
    step=pdp-save
    old=$(at 'AT+CGDCONT?' 8)
    restore=$(printf '%s\n' "$old" | tr -d '\r' | sed -n 's/^+CGDCONT: *3,/AT+CGDCONT=3,/p' | tail -n 1)
    [ -n "$restore" ] || restore='AT+CGDCONT=3'
    printf '%s\n' "$restore" > "$CELLULAR_RUN/cgdcont3.restore"
    apn=$(cat "$CELLULAR_RUN/apn")
    step=pdp-set
    printf 'AT+CGDCONT=3,"IP","%s"\n' "$apn" | cellular-at "$at_port" - 15 >/dev/null
    unset apn old restore
    step=packet-attachment
    attached=$(at 'AT+CGATT?' 8 | tr -d '\r')
    if printf '%s\n' "$attached" | grep -qx '+CGATT: 0'; then
        at 'AT+CGATT=1' 20 >/dev/null
        attached=$(at 'AT+CGATT?' 8 | tr -d '\r')
    fi
    printf '%s\n' "$attached" | grep -qx '+CGATT: 1' || exit 1
    event observed || :
    if [ -e /etc/resolv.conf ]; then cp /etc/resolv.conf "$CELLULAR_RUN/resolv.before";
    else : > "$CELLULAR_RUN/resolv.absent"; fi
    rm -f /run/ppp/resolv.conf
    step=ppp-launch
    cellular-ppp "$data_port" >/dev/null 2>> "$CELLULAR_RUN/events.log"
    step=ppp-link
    i=0
    while [ "$i" -lt 45 ]; do
        if link_ready; then cp /run/ppp/resolv.conf /etc/resolv.conf; exit 0; fi
        ppp_owned || exit 1
        if [ "$(awk '{print $3}' "/proc/$pid/stat")" = Z ]; then
            step=ppp-exited
            exit 1
        fi
        sleep 1; i=$((i+1))
    done
    exit 1
    ;;
status)
    step=link-status
    link_ready
    # Check registration too: disallow an unnoticed transition into roaming.
    reg=$(at 'AT+CEREG?' 8) || exit 14
    status=$(printf '%s\n' "$reg" | tr -d '\r' | sed -n 's/^+CEREG: *[0-9]*, *\([0-9]*\).*$/\1/p' | tail -n 1)
    case "$status" in 1) ;; 5) exit 13;; *) exit 14;; esac
    ;;
off)
    step=ppp-stop
    if [ -e "$CELLULAR_RUN/pppd.owner" ]; then
        read -r pid start extra < "$CELLULAR_RUN/pppd.owner"
        case "$pid" in ''|*[!0-9]*) exit 1;; esac
        [ "$pid" -gt 1 ] && [ -z "$extra" ] || exit 1
        if [ -e "/proc/$pid" ]; then
            ppp_owned || exit 1
            kill "$pid" 2>/dev/null || true
            i=0
            while [ -r "/proc/$pid/stat" ] && [ "$(awk '{print $3}' "/proc/$pid/stat")" != Z ] && [ "$i" -lt 12 ]; do
                sleep 1; i=$((i+1))
            done
            [ ! -r "/proc/$pid/stat" ] || [ "$(awk '{print $3}' "/proc/$pid/stat")" = Z ] || exit 1
        fi
        rm -f "$CELLULAR_RUN/pppd.owner"
    fi
    # A launcher that never published ownership cannot have released its gate.
    rm -f "$CELLULAR_RUN/pppd.owner.new"
    ! ifconfig ppp0 >/dev/null 2>&1 || exit 1
    step=pdp-restore
    if [ -s "$CELLULAR_RUN/cgdcont3.restore" ]; then
        at ATE0 8 >/dev/null
        cellular-at "$(cellular_at_port)" - 15 < "$CELLULAR_RUN/cgdcont3.restore" >/dev/null
        rm -f "$CELLULAR_RUN/cgdcont3.restore"
    fi
    step=dns-restore
    if [ -e "$CELLULAR_RUN/resolv.before" ]; then cp "$CELLULAR_RUN/resolv.before" /etc/resolv.conf;
    elif [ -e "$CELLULAR_RUN/resolv.absent" ]; then rm -f /etc/resolv.conf; fi
    rm -f "$CELLULAR_RUN/resolv.before" "$CELLULAR_RUN/resolv.absent"
    # Release a potentially interrupted ON_OFF pulse before normal shutdown.
    step=power-off
    cellular_set cellular_on_off 0
    if cellular-status on; then at 'AT#SHDN' 8 >/dev/null 2>&1 || true; cellular_wait_status off 20 || true; fi
    "$SELF/cellular-power.sh" normal-off
    cellular-status off
    step=usb-release
    [ "$(cellular_list_ports | wc -l)" -eq 0 ]
    [ "$(cellular_list_netdevs | wc -l)" -eq 0 ]
    rm -f "$CELLULAR_RUN/owned" "$CELLULAR_RUN/apn" "$CELLULAR_RUN/operator"
    ;;
*) exit 2;;
esac
