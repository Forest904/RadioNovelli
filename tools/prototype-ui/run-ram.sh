#!/bin/sh
exec sh "$(dirname -- "$0")/../../app/scripts/development/run-ram.sh" "$@"
