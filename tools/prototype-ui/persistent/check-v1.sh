#!/bin/sh
exec sh "$(dirname -- "$0")/../../../app/packaging/persistent/check-v1.sh" "$@"
