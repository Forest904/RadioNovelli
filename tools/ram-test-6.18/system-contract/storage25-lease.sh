#!/bin/sh
# The bench requires an on-link IPv4 address. Leave gateway and DNS alone.
set -eu
[ "$interface" = wlan0 ]
case "$1" in
    bound|renew) ifconfig "$interface" "${ip:?}" netmask "${subnet:?}" up ;;
    deconfig) ifconfig "$interface" 0.0.0.0 ;;
esac
