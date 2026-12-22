#!/usr/bin/env bash
# Offline only. Compare the candidate and historic writers using private data.
set -euo pipefail
root=$(cd -- "$(dirname -- "$0")/../.." && pwd)
cd "$root"
work=$(mktemp -d "${RADIONOVELLI_BUILD_ROOT:?}/interop.XXXXXX")
trap 'rm -r -- "$work"' EXIT
probe="$root/app/tests/integration/persistence_compat.c"
generated=${1:?pass the host build generated directory}
generated=$(realpath "$generated")
gcc -O2 -Iapp -I"$generated" "$probe" app/src/platform/storage/{persistent_state,record,preferences,personal_store}.c \
    app/src/core/{preferences/personal,system/form,connectivity/cellular,system/time_policy}.c -o "$work/current"
for revision in c60f4fa bf2bf31 aa22fc9; do
    mkdir "$work/$revision"
    if [[ $revision == aa22fc9 ]]; then
        git archive "$revision" app/src | tar -x -C "$work/$revision"
        (cd "$work/$revision/app"
         gcc -O2 -I. -I"$generated" "$probe" src/platform/storage/{persistent_state,record,preferences,personal_store}.c \
             src/core/{preferences/personal,system/form,connectivity/cellular,system/time_policy}.c -o "$work/legacy")
    else
        git archive "$revision" tools/prototype-ui/core tools/prototype-ui/platform |
            tar -x -C "$work/$revision"
        (cd "$work/$revision/tools/prototype-ui"
         gcc -O2 -DRADIO_BEFORE_MOVE -I. -I"$generated" "$probe" platform/{persistent_state,personal_store}.c \
             core/{personal,form,cellular,time_policy}.c -o "$work/legacy")
    fi
    for gain in {-6..6}; do
        directory="$work/$revision/$gain"
        mkdir -m700 "$directory"
        "$work/legacy" "$directory" "$gain" write
        "$work/current" "$directory" "$gain"
        next=$((gain==6 ? -6 : gain+1))
        "$work/current" "$directory" "$next" write
        "$work/legacy" "$directory" "$next"
    done
    echo "PASS preferences, curves and presets with $revision"
done
