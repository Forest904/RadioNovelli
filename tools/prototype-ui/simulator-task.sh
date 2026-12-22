#!/bin/sh
exec bash "$(dirname -- "$0")/../../app/scripts/development/simulator-task.sh" "$@"
