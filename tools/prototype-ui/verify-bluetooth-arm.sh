#!/bin/sh
exec bash "$(dirname -- "$0")/../../app/scripts/diagnostics/verify-bluetooth-arm.sh" "$@"
