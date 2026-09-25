#!/bin/sh
set -eu

RUN=/run/cellular
FILE=$RUN/apn
old_stty=$(stty -g </dev/console)

restore_echo() {
	stty "$old_stty" </dev/console 2>/dev/null || true
}

mkdir -p "$RUN"
umask 077
trap restore_echo 0 1 2 15
printf 'Operator APN: ' >/dev/console
stty -echo </dev/console
if ! IFS= read -r apn </dev/console; then
	printf '\nfailed to read APN\n' >/dev/console
	exit 1
fi
restore_echo
trap - 0 1 2 15
printf '\n' >/dev/console

case "$apn" in
	''|*[!A-Za-z0-9.-]*) echo 'APN must use only letters, digits, dot and hyphen' >&2; exit 1 ;;
esac
[ "${#apn}" -le 100 ] || { echo 'APN is longer than 100 characters' >&2; exit 1; }
printf '%s\n' "$apn" > "$FILE.tmp"
mv "$FILE.tmp" "$FILE"
chmod 0600 "$FILE"
unset apn
echo 'APN stored in volatile /run/cellular/apn with mode 0600'
