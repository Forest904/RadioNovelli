#!/bin/sh
set -eu
case "${1:-}" in
start)
    mode=${2:---persistent}
    case "$mode" in --ram|--persistent) ;; *) exit 2;; esac
    if [ ! -S /run/radio4g-camera.sock ]; then
        if [ -f /run/radio4g-camera-service.log ] && [ ! -L /run/radio4g-camera-service.log ]; then
            if tail -c 65536 /run/radio4g-camera-service.log > /run/radio4g-camera-service.previous.log; then
                chmod 600 /run/radio4g-camera-service.previous.log || :
            fi
        fi
        radio4g-camera "$mode" </dev/null >/run/radio4g-camera-service.log 2>&1 &
    fi
    i=0
    # The socket is created before gallery_scan validates every persisted RAW.
    # With a populated gallery the first status request can time out; retry
    # against the same daemon instead of treating that startup as a boot failure.
    while [ "$i" -lt 20 ]; do
        if [ -S /run/radio4g-camera.sock ] && radio4g-camera --status; then exit 0; fi
        sleep 1; i=$((i+1))
    done
    exit 1;;
idle) radio4g-camera --idle; exec radio4g-camera-hardware idle;;
finish) exec radio4g-camera --finish;;
*) exit 2;;
esac
