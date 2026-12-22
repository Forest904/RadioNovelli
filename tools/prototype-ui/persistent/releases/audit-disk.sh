#!/bin/sh
exec sh "$(dirname -- "$0")/../../../../app/packaging/persistent/releases/audit-disk.sh" "$@"
