#!/bin/sh
exec sh "$(dirname -- "$0")/../../../app/packaging/persistent/inventory-p4.sh" "$@"
