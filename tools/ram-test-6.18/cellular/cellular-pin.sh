#!/bin/sh
set -eu
SELF=$(CDPATH= cd -- "$(dirname -- "$0")" && pwd)
. "$SELF/cellular-common.sh"
mkdir -p "$CELLULAR_RUN"
port=$(cellular_at_port) || { echo 'no Telit AT port' >&2; exit 1; }
# Disable command echo before any secret is sent.  Abort if it is not accepted,
# otherwise a modem echo could copy the PIN into the serial capture.
cellular-at "$port" ATE0 8 >/dev/null
state=$(cellular-at "$port" 'AT+CPIN?' 8)
printf '%s\n' "$state"
printf '%s\n' "$state" | grep -q '+CPIN: SIM PIN' || {
	printf '%s\n' "$state" | grep -q '+CPIN: READY' && exit 0
	echo 'SIM is not asking for its PIN; refusing to consume an attempt' >&2
	exit 1
}

old_stty=$(stty -g </dev/console)
trap 'stty "$old_stty" </dev/console 2>/dev/null || true; unset pin' EXIT HUP INT TERM
printf 'SIM PIN (input hidden, one attempt only): ' >/dev/console
stty -echo </dev/console
IFS= read -r pin </dev/console
stty "$old_stty" </dev/console
printf '\n' >/dev/console
case "$pin" in
	*[!0-9]*|'') echo 'PIN must contain digits only' >&2; exit 1 ;;
esac
[ "${#pin}" -ge 4 ] && [ "${#pin}" -le 8 ] || {
	echo 'PIN length must be 4 to 8 digits' >&2
	exit 1
}
printf 'AT+CPIN="%s"\n' "$pin" | cellular-at "$port" - 15
unset pin
sleep 3
cellular-at "$port" 'AT+CPIN?' 8 | grep -q '+CPIN: READY'
echo 'SIM_READY=1'
