#!/usr/bin/env bash
set -euo pipefail
source_dir=$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")/.." && pwd)
output=${1:?Usage: build-qemu.sh NEW_OUTPUT_DIRECTORY}
if test -e "$output"; then
  echo "Output already exists: $output" >&2
  exit 2
fi
mkdir -p "$output"
common=(-static -std=c11 -O2 -UNDEBUG -I"$source_dir" -pthread)
arm-linux-gnueabihf-gcc "${common[@]}" \
  "$source_dir/tests/app_coordinator_test.c" \
  "$source_dir/application/coordinator.c" "$source_dir/application/diagnostics.c" \
  "$source_dir/core/resources.c" -o "$output/coordinator-arm"
arm-linux-gnueabihf-gcc "${common[@]}" \
  "$source_dir/tests/source_matrix_test.c" "$source_dir/core/player.c" \
  "$source_dir/core/resources.c" -o "$output/source-matrix-arm"
arm-linux-gnueabihf-gcc "${common[@]}" \
  "$source_dir/tests/t4b_uart_test.c" "$source_dir/platform/t4b_uart.c" \
  "$source_dir/services/t4b_transaction.c" "$source_dir/services/t4b_frame.c" \
  -lutil -o "$output/uart-arm"
arm-linux-gnueabihf-gcc "${common[@]}" \
  "$source_dir/tests/fm_scan_pty_test.c" "$source_dir/platform/fm_scan.c" \
  "$source_dir/platform/linux_audio.c" "$source_dir/platform/fm_linux.c" \
  "$source_dir/platform/fm_board.c" "$source_dir/services/fm_sequence.c" \
  "$source_dir/services/fm_rds.c" "$source_dir/services/mock_audio.c" \
  "$source_dir/services/mock_catalog.c" "$source_dir/platform/t4b_uart.c" \
  "$source_dir/services/t4b_transaction.c" "$source_dir/services/t4b_frame.c" \
  "$source_dir/core/player.c" "$source_dir/core/resources.c" \
  -Wl,--wrap=t4b_uart_open -Wl,--wrap=t4b_uart_acquire -Wl,--wrap=pthread_create -lutil -o "$output/fm-scan-pty-arm"
arm-linux-gnueabihf-gcc "${common[@]}" \
  "$source_dir/tests/dab_scan_test.c" "$source_dir/services/fm_rds.c" \
  -o "$output/dab-scan-arm"
arm-linux-gnueabihf-gcc "${common[@]}" \
  "$source_dir/tests/fm_integration_test.c" "$source_dir/platform/fm_scan.c" \
  "$source_dir/platform/linux_audio.c" "$source_dir/platform/fm_linux.c" \
  "$source_dir/platform/fm_board.c" "$source_dir/services/fm_sequence.c" \
  "$source_dir/services/fm_rds.c" "$source_dir/services/mock_audio.c" \
  "$source_dir/services/mock_catalog.c" "$source_dir/core/player.c" \
  "$source_dir/core/resources.c" -o "$output/dab-identity-arm"
arm-linux-gnueabihf-gcc "${common[@]}" \
  "$source_dir/tests/bounded_command_test.c" "$source_dir/platform/bounded_command.c" \
  -o "$output/bt-pending-arm"
media=${RADIONOVELLI_BUILD_ROOT:?}/firmware/ui-prototype/media-arm/install
identity=${RADIO_IDENTITY_INCLUDE:-$(dirname "$output")/arm-a/generated}
arm-linux-gnueabihf-gcc "${common[@]}" -DMIC_TESTING -DMIC_WRITER_TEST -I"$media/include" -I"$identity" \
  "$source_dir/microphone/test.c" "$source_dir/microphone/service.c" \
  "$source_dir/microphone/wav.c" "$source_dir/platform/persistent_state.c" \
  "$media/lib/libmbedcrypto.a" -lm -o "$output/mic-writer-arm"
for name in pcm-equalizer tuner-pcm; do
  if test "$name" = pcm-equalizer; then
    sources=("$source_dir/tests/pcm_equalizer_test.c")
  else
    sources=("$source_dir/tests/tuner_pcm_test.c" "$source_dir/platform/tuner_pcm.c"
      "$source_dir/platform/eq_settings.c" "$source_dir/services/music_clip.c")
  fi
  arm-linux-gnueabihf-gcc "${common[@]}" -I"$media/include" \
    -I"${RADIO_TINYALSA_ROOT:-$HOME/radionovelli-6.18/tinyalsa}/include" \
    "${sources[@]}" "$source_dir/services/pcm_equalizer.c" \
    -L"$media/lib" -lavfilter -lswresample -lavutil -lm -o "$output/$name-arm"
done
arm-linux-gnueabihf-gcc "${common[@]}" -I"$identity" \
  "$source_dir/tests/personal_test.c" "$source_dir/platform/personal_store.c" \
  "$source_dir/platform/persistent_state.c" "$source_dir/core/personal.c" \
  "$source_dir/core/form.c" "$source_dir/core/cellular.c" "$source_dir/core/time_policy.c" \
  "$source_dir/application/radio_favorites.c" -Wl,--wrap=fsync,--wrap=write -o "$output/personal-arm"
sha256sum "$output"/* > "$output/SHA256SUMS"
