#!/bin/sh
exec bash "$(dirname -- "$0")/../../app/scripts/development/test-host-contracts.sh" "$@"
