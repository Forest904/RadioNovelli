#!/bin/sh
exec sh "$(dirname -- "$0")/../../app/scripts/diagnostics/fm-listen-diagnostic.sh" "$@"
