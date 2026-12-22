#!/bin/sh
exec sh "$(dirname -- "$0")/../../../app/packaging/persistent/stage-u24.sh" "$@"
