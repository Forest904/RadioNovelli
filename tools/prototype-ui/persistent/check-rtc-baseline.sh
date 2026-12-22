#!/bin/sh
exec bash "$(dirname -- "$0")/../../../app/packaging/persistent/check-rtc-baseline.sh" "$@"
