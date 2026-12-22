#!/bin/sh
exec sh "$(dirname -- "$0")/../../../app/packaging/persistent/data.sh" "$@"
