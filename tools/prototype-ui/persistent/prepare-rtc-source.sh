#!/bin/sh
exec bash "$(dirname -- "$0")/../../../app/packaging/persistent/prepare-rtc-source.sh" "$@"
