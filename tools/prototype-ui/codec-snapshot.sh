#!/bin/sh
exec sh "$(dirname -- "$0")/../../app/scripts/diagnostics/codec-snapshot.sh" "$@"
