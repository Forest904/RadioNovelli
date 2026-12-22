#!/bin/sh
exec sh "$(dirname -- "$0")/../../../app/packaging/persistent/cellular-common.sh" "$@"
