#!/usr/bin/env bash
set -euo pipefail
source_dir=$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")/../.." && pwd)
output=${1:?Usage: sanitizers.sh NEW_OUTPUT_DIRECTORY}
if test -e "$output"; then
  echo "Output already exists: $output" >&2
  exit 2
fi
mkdir -p "$output"
common=(-std=c11 -O1 -g -UNDEBUG -fno-omit-frame-pointer -fsanitize=address,undefined
  -I"$source_dir" -pthread)
gcc "${common[@]}" "$source_dir/tests/integration/app_coordinator_test.c" \
  "$source_dir/src/application/playback/coordinator.c" "$source_dir/src/application/diagnostics/diagnostics.c" \
  "$source_dir/src/core/resources/resources.c" -o "$output/coordinator"
gcc "${common[@]}" "$source_dir/tests/unit/source_matrix_test.c" \
  "$source_dir/src/core/player/player.c" "$source_dir/src/core/resources/resources.c" -o "$output/source-matrix"
gcc "${common[@]}" "$source_dir/tests/unit/t4b_uart_test.c" \
  "$source_dir/src/platform/tuner/t4b_uart.c" "$source_dir/src/services/protocols/t4b_transaction.c" \
  "$source_dir/src/services/protocols/t4b_frame.c" -lutil -o "$output/uart"
export ASAN_OPTIONS=detect_leaks=1:halt_on_error=1
gcc "${common[@]}" "$source_dir/tests/unit/dab_scan_test.c" \
  "$source_dir/src/services/radio/fm_rds.c" -o "$output/dab-scan"
export UBSAN_OPTIONS=halt_on_error=1:print_stacktrace=1
gcc "${common[@]}" "$source_dir/tests/stress/playback.c" "$source_dir/src/core/player/player.c" \
  "$source_dir/src/core/resources/resources.c" -o "$output/playback"
for test in coordinator source-matrix uart dab-scan playback; do
  "$output/$test" > "$output/$test.log" 2>&1
done
