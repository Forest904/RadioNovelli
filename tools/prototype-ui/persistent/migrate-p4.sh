#!/bin/sh
exec sh "$(dirname -- "$0")/../../../app/packaging/persistent/migrate-p4.sh" "$@"
