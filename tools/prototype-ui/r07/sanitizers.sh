#!/bin/sh
exec bash "$(dirname -- "$0")/../../../app/verification/r07/sanitizers.sh" "$@"
