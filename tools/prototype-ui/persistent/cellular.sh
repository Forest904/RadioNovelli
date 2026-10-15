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
at() { cellular-at "$(cellular_at_port)" "$@"; }
# Only an explicitly owned pppd may be signalled. Preserve ownership on failure.
ppp_owned() {
    [ -s "$CELLULAR_RUN/pppd.pid" ] && [ -s "$CELLULAR_RUN/pppd.start" ] || return 1
    pid=$(cat "$CELLULAR_RUN/pppd.pid")
    case "$pid" in ''|*[!0-9]*) return 1;; esac
    [ -r "/proc/$pid/stat" ] || return 1
    [ "$(cat "/proc/$pid/comm")" = pppd ] || return 1
    [ "$(awk '{print $22}' "/proc/$pid/stat")" = "$(cat "$CELLULAR_RUN/pppd.start")" ]
}
link_ready() {
    ppp_owned || return 1
    [ "$(awk '{print $3}' "/proc/$pid/stat")" != Z ] || return 1
    [ "$(route -n | awk '$1=="0.0.0.0" {print $8}')" = ppp0 ] || return 1
    ifconfig ppp0 | grep -q 'inet addr:' || return 1
    [ -s /etc/ppp/resolv.conf ]
}
case "${1:-}" in
on)
    # Refuse to steal a modem left active by another process or failed session.
    [ ! -e "$CELLULAR_RUN/owned" ] || exit 20
    cellular-status off || exit 20
    : > "$CELLULAR_RUN/owned"
    "$SELF/cellular-power.sh" on
    at ATE0 8 >/dev/null
    at 'AT+CGMI' 8 | grep -qi Telit
    at 'AT+CGMM' 8 | grep -qi LE910
    ;;
probe)
    at ATE0 8 >/dev/null
    sim=$(at 'AT+CPIN?' 8) || exit 11
    case "$sim" in
        *'+CPIN: SIM PIN'*) [ ! -e "$CELLULAR_RUN/pin-attempted" ] || exit 12; exit 10;;
        *'+CPIN: SIM PUK'*) exit 12;;
        *'+CPIN: READY'*) ;;
        *) exit 11;;
    esac
    reg=$(at 'AT+CEREG?' 8) || exit 14
    status=$(printf '%s\n' "$reg" | tr -d '\r' | sed -n 's/^+CEREG: *[0-9]*, *\([0-9]*\).*$/\1/p' | tail -n 1)
    case "$status" in 1) ;; 5) exit 13;; *) exit 14;; esac
    at 'AT+COPS?' 8 | tr -d '\r' | sed -n 's/^+COPS: *[^,]*,[^,]*,"\([^"]*\)".*/\1/p' | tr -cd 'A-Za-z0-9 ._-\n' | head -c 63 > "$CELLULAR_RUN/operator"
    ;;
pin)
    # Latch survives app restarts and disconnects; one attempt per Linux boot.
    [ ! -e "$CELLULAR_RUN/pin-attempted" ] || exit 12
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
    IFS= read -r apn
    case "$apn" in ''|*[!A-Za-z0-9.-]*) exit 2;; esac
    [ "${#apn}" -le 100 ] || exit 2
    printf '%s\n' "$apn" > "$CELLULAR_RUN/apn"
    ;;
connect)
    [ -e "$CELLULAR_RUN/owned" ] && [ -s "$CELLULAR_RUN/apn" ]
    [ ! -e "$CELLULAR_RUN/pppd.pid" ]
    ! ifconfig ppp0 >/dev/null 2>&1
    [ -z "$(route -n | awk '$1=="0.0.0.0" {print $8}')" ]
    "$0" probe
    at_port=$(cellular_at_port)
    data_port=$(cellular_data_port)
    [ "$at_port" != "$data_port" ]
    # Refuse multiple USB parents or guessed alternative serial compositions.
    [ "$(cellular_list_ports | awk '{print $1}' | sort -u | wc -l)" -eq 1 ]
    case "$at_port:$data_port" in /dev/ttyACM*:/dev/ttyACM*) ;; *) exit 1;; esac
    old=$(at 'AT+CGDCONT?' 8)
    restore=$(printf '%s\n' "$old" | tr -d '\r' | sed -n 's/^+CGDCONT: *3,/AT+CGDCONT=3,/p' | tail -n 1)
    [ -n "$restore" ] || restore='AT+CGDCONT=3'
    printf '%s\n' "$restore" > "$CELLULAR_RUN/cgdcont3.restore"
    apn=$(cat "$CELLULAR_RUN/apn")
    printf 'AT+CGDCONT=3,"IP","%s"\n' "$apn" | cellular-at "$at_port" - 15 >/dev/null
    unset apn old restore
    if [ -e /etc/resolv.conf ]; then cp /etc/resolv.conf "$CELLULAR_RUN/resolv.before";
    else : > "$CELLULAR_RUN/resolv.absent"; fi
    rm -f /etc/ppp/resolv.conf
    # setsid separates the bearer lifetime from this short command's watchdog.
    setsid /usr/sbin/pppd "$data_port" 115200 nodetach noauth noipdefault \
        ipcp-accept-local ipcp-accept-remote defaultroute usepeerdns \
        mtu 1280 mru 1280 lcp-echo-interval 10 lcp-echo-failure 3 maxfail 1 \
        connect /usr/bin/cellular-chat.sh >/dev/null 2>&1 &
    pid=$!
    echo "$pid" > "$CELLULAR_RUN/pppd.pid"
    # Wait for exec before recording process identity.
    i=0
    while [ "$i" -lt 20 ]; do
        [ ! -r "/proc/$pid/comm" ] || [ "$(cat "/proc/$pid/comm")" != pppd ] || break
        sleep 0.1; i=$((i+1))
    done
    [ "$(cat "/proc/$pid/comm")" = pppd ]
    awk '{print $22}' "/proc/$pid/stat" > "$CELLULAR_RUN/pppd.start"
    i=0
    while [ "$i" -lt 45 ]; do
        if link_ready; then cp /etc/ppp/resolv.conf /etc/resolv.conf; exit 0; fi
        ppp_owned || exit 1
        sleep 1; i=$((i+1))
    done
    exit 1
    ;;
status)
    link_ready
    # Check registration too: disallow an unnoticed transition into roaming.
    reg=$(at 'AT+CEREG?' 8) || exit 14
    status=$(printf '%s\n' "$reg" | tr -d '\r' | sed -n 's/^+CEREG: *[0-9]*, *\([0-9]*\).*$/\1/p' | tail -n 1)
    case "$status" in 1) ;; 5) exit 13;; *) exit 14;; esac
    ;;
off)
    if [ -e "$CELLULAR_RUN/pppd.pid" ]; then
        pid=$(cat "$CELLULAR_RUN/pppd.pid")
        case "$pid" in ''|*[!0-9]*) exit 1;; esac
        if [ -e "/proc/$pid" ]; then
            ppp_owned || exit 1
            kill "$pid" 2>/dev/null || true
            i=0
            while [ -r "/proc/$pid/stat" ] && [ "$(awk '{print $3}' "/proc/$pid/stat")" != Z ] && [ "$i" -lt 12 ]; do
                sleep 1; i=$((i+1))
            done
            [ ! -r "/proc/$pid/stat" ] || [ "$(awk '{print $3}' "/proc/$pid/stat")" = Z ] || exit 1
        fi
        rm -f "$CELLULAR_RUN/pppd.pid" "$CELLULAR_RUN/pppd.start"
    fi
    ! ifconfig ppp0 >/dev/null 2>&1 || exit 1
    if [ -s "$CELLULAR_RUN/cgdcont3.restore" ]; then
        at ATE0 8 >/dev/null
        cellular-at "$(cellular_at_port)" - 15 < "$CELLULAR_RUN/cgdcont3.restore" >/dev/null
        rm -f "$CELLULAR_RUN/cgdcont3.restore"
    fi
    if [ -e "$CELLULAR_RUN/resolv.before" ]; then cp "$CELLULAR_RUN/resolv.before" /etc/resolv.conf;
    elif [ -e "$CELLULAR_RUN/resolv.absent" ]; then rm -f /etc/resolv.conf; fi
    rm -f "$CELLULAR_RUN/resolv.before" "$CELLULAR_RUN/resolv.absent"
    # Release a potentially interrupted ON_OFF pulse before normal shutdown.
    cellular_set cellular_on_off 0
    if cellular-status on; then at 'AT#SHDN' 8 >/dev/null 2>&1 || true; cellular_wait_status off 20 || true; fi
    "$SELF/cellular-power.sh" normal-off
    cellular-status off
    [ "$(cellular_list_ports | wc -l)" -eq 0 ]
    [ "$(cellular_list_netdevs | wc -l)" -eq 0 ]
    rm -f "$CELLULAR_RUN/owned" "$CELLULAR_RUN/apn" "$CELLULAR_RUN/operator"
    ;;
*) exit 2;;
esac
