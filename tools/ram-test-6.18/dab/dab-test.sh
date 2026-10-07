#!/bin/sh
# RAM-only manual harness. No automatic scan and no speaker activation.
set -eu
case "${1:-}" in
  --inspect) [ "$#" = 1 ] || exit 2 ;;
  --catalog) [ "$#" = 1 ] || exit 2 ;;
  --play-stored)
    [ "$#" = 2 ] || exit 2
    case "$2" in *[!0-9]*|'') exit 2;; esac
    [ "$2" -ge 5 ] && [ "$2" -le 60 ] || exit 2
    [ -n "${DAB_RF_REFERENCE:-}" ] || exit 2
    ;;
  --scan)
    [ "$#" = 4 ] && [ "$4" = --accept-db-rebuild ] || exit 2
    case "$2:$3" in *[!0-9:]*|:*|*:) exit 2;; esac
    [ "$2" -le "$3" ] && [ "$3" -le 40 ] || exit 2
    [ -n "${DAB_RF_REFERENCE:-}" ] || { echo 'Set DAB_RF_REFERENCE to the new RF condition/reference and channel'; exit 2; }
    ;;
  *) echo 'Usage: dab-test.sh --inspect | --catalog | --scan START END --accept-db-rebuild | --play-stored SECONDS'; exit 2;;
esac
[ "$(id -u)" = 0 ]
[ -p /run/board.fifo ]
[ -r /sys/kernel/debug/gpio ]
[ "$(pidof boardctl | wc -w)" = 1 ]
[ "$(cat /proc/sys/kernel/tainted)" = 0 ]
if grep -q '/dev/mmcblk' /proc/mounts; then echo 'Internal storage mounted'; exit 3; fi
if pidof radio4g-ui Oceanus oceanus dab-diagnostic aplay tinyplay >/dev/null; then
  echo 'UI/tuner/audio owner still active'; exit 3
fi
# Refuse any existing UART reader, including one not using our lock.
for fd in /proc/[0-9]*/fd/*; do
  [ "$(readlink "$fd" 2>/dev/null || :)" != /dev/ttymxc4 ] || exit 3
done
mkdir /run/dab-test.lock
child=
check_level() {
  awk -v name="ram-$1" -v level="$2" '
    index($0,name) && $0 ~ /out/ {
      if ((level==0 && $0 ~ / lo([[:space:]]|$)/) ||
          (level==1 && $0 ~ / hi([[:space:]]|$)/)) ok=1
    } END {exit !ok}' /sys/kernel/debug/gpio
}
set_level() {
  # Nonblocking FIFO open/write if boardctl has died; then verify GPIO.
  dab-fifo "$1" "$2" || return 1
  sleep 0.1
  check_level "$1" "$2"
}
safe() {
  safe_rc=0
  for pair in amp_unmute:0 amp_fault:1 amp_power:0 speaker_l:0 speaker_r:0 dab_power:0 dab_enable:0 dab_reset_n:1; do
    set_level "${pair%:*}" "${pair#*:}" || safe_rc=1
  done
  [ "$safe_rc" = 0 ]
}
cleanup() {
  result=$?
  trap - EXIT INT TERM
  if [ -n "$child" ]; then kill -TERM "$child" 2>/dev/null || :; wait "$child" 2>/dev/null || :; fi
  if safe && [ "$(cat /proc/sys/kernel/tainted)" = 0 ] && ! grep -q '/dev/mmcblk' /proc/mounts; then
    echo "DAB_CLEANUP gpio_safe=1 tainted=0 storage_unmounted=1 exit=$result"
  else
    echo 'DAB_CLEANUP gpio_safe=unconfirmed'; result=20
  fi
  rmdir /run/dab-test.lock
  exit "$result"
}
trap cleanup EXIT
trap 'exit 130' INT TERM
safe
echo "DAB_REFERENCE=${DAB_RF_REFERENCE:-inventory-only}"
set_level dab_reset_n 0
sleep 0.1
set_level dab_reset_n 1
sleep 0.1
set_level dab_power 1
sleep 5
DAB_PREFLIGHT_OK=1 dab-diagnostic "$@" &
child=$!
result=0
wait "$child" || result=$?
child=
exit "$result"
