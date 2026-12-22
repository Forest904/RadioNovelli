#!/bin/sh
exec bash "$(dirname -- "$0")/../../../app/packaging/persistent/build-rtc.sh" "$@"
