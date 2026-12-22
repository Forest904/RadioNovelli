#!/usr/bin/env bash
set -euo pipefail
source_dir=$(cd -- "$(dirname -- "$0")/../.." && pwd)
python3 "$source_dir/verification/boundaries/check-boundaries.py" --contracts-only
build=$(mktemp -d "${RADIONOVELLI_BUILD_ROOT:?Set an external build root}/contracts.XXXXXX")
cmake -S "$source_dir" -B "$build" -DRADIO_HOST_CONTRACTS_ONLY=ON -DBUILD_TESTING=ON
cmake --build "$build" --parallel "${JOBS:-4}"
ctest --test-dir "$build" --output-on-failure --no-tests=error --timeout 90
