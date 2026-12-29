if(RADIO_UI_LINUX)
  set(RADIO_TINYALSA_ROOT "$ENV{HOME}/radionovelli-6.18/tinyalsa" CACHE PATH "Validated TinyALSA source tree")
  if(NOT EXISTS "${RADIO_TINYALSA_ROOT}/src/libtinyalsa.a")
    message(FATAL_ERROR "Validated patched TinyALSA static archive required for FM adapter")
  endif()
  add_executable(radio4g-fm-codec-probe src/platform/tuner/fm_codec_probe.c src/platform/linux/board_port.c)
  target_include_directories(radio4g-fm-codec-probe PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}
    "${RADIO_TINYALSA_ROOT}/include")
  target_link_libraries(radio4g-fm-codec-probe PRIVATE "${RADIO_TINYALSA_ROOT}/src/libtinyalsa.a")
  target_compile_options(radio4g-fm-codec-probe PRIVATE -Wall -Wextra -Wpedantic -Werror)
  target_link_options(radio4g-fm-codec-probe PRIVATE -static)
  add_library(radio_fm_linux
    src/platform/audio/linux_audio.c src/platform/tuner/fm_linux.c src/platform/tuner/fm_scan.c src/platform/tuner/fm_board.c
    src/platform/linux/board_port.c src/platform/tuner/fm_mixer.c src/platform/tuner/fm_codec.c src/platform/tuner/t4b_uart.c
    src/services/radio/fm_sequence.c src/services/protocols/t4b_transaction.c src/services/protocols/t4b_frame.c src/services/radio/fm_rds.c)
  target_include_directories(radio_fm_linux PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}
    PRIVATE "${RADIO_TINYALSA_ROOT}/include")
  target_link_libraries(radio_fm_linux PUBLIC m radio_mock "${RADIO_TINYALSA_ROOT}/src/libtinyalsa.a" pthread)
  target_compile_options(radio_fm_linux PRIVATE -Wall -Wextra -Wpedantic -Werror)
  foreach(helper cellular-at cellular-status)
    if(helper STREQUAL "cellular-at")
      add_executable(${helper} packaging/persistent/cellular-at.c)
    else()
      add_executable(${helper} ../tools/ram-test-6.18/cellular/${helper}.c)
    endif()
    target_compile_options(${helper} PRIVATE -Wall -Wextra -Werror)
    target_link_options(${helper} PRIVATE -static)
  endforeach()
  add_executable(radio4g-boardctl ../tools/ram-test-6.18/common/boardctl.c)
  add_executable(cellular-control packaging/persistent/cellular-control.c)
  add_executable(cellular-ppp packaging/persistent/cellular-ppp.c)
  foreach(helper radio4g-boardctl cellular-control cellular-ppp)
    target_compile_options(${helper} PRIVATE -Wall -Wextra -Werror)
    target_link_options(${helper} PRIVATE -static)
  endforeach()
  set(RADIO_APP radio4g-ui)
  add_executable(radio4g-wifi-certificates components/wifi/certificates.c ${RADIO_STORE_SOURCES})
  target_include_directories(radio4g-wifi-certificates PRIVATE ${CMAKE_CURRENT_SOURCE_DIR} "${RADIO_WIFI_PREFIX}/include")
  target_link_libraries(radio4g-wifi-certificates PRIVATE "${RADIO_WIFI_PREFIX}/lib/libcrypto.a" pthread dl)
  target_link_options(radio4g-wifi-certificates PRIVATE -static)
  target_compile_options(radio4g-wifi-certificates PRIVATE -Wall -Wextra -Werror)
  add_custom_command(OUTPUT local_video_assets.h
    COMMAND ${Python3_EXECUTABLE} ${CMAKE_CURRENT_SOURCE_DIR}/cmake/embed-local-video.py
            ${CMAKE_CURRENT_BINARY_DIR}/local_video_assets.h
    DEPENDS cmake/embed-local-video.py config/mpv-output.json src/ui/video/layout.h src/platform/video_controls.lua src/platform/dvd_title.py
    VERBATIM)
  add_executable(${RADIO_APP} local_video_assets.h src/platform/linux_main.c
    src/platform/linux/gates.c src/platform/linux/controls.c
    src/platform/linux/shutdown.c src/platform/media/local_video.c src/platform/audio/jack_input.c src/platform/linux/backlight.c src/platform/tuner/fm_catalog_runner.c src/platform/storage/preferences_runner.c src/platform/storage/personal_runner.c src/platform/storage/personal_store.c src/platform/workers/capture_runner.c src/platform/workers/shutdown_runner.c src/platform/workers/shutdown_worker.c src/platform/connectivity/bluetooth_runner.c src/platform/workers/time_runner.c src/platform/connectivity/network_runner.c src/platform/connectivity/cellular_linux.c src/platform/tuner/dab_catalog.c src/platform/linux/linux_display.c src/platform/linux/linux_touch.c src/platform/linux/linux_controls.c src/platform/connectivity/linux_wifi.c src/platform/connectivity/wifi_profiles.c src/platform/workers/bounded_command.c src/platform/workers/child_reap.c)
  target_link_options(${RADIO_APP} PRIVATE -static)
  target_link_libraries(${RADIO_APP} PRIVATE radio_fm_linux radio_time_linux)
  target_include_directories(${RADIO_APP} PRIVATE "${CMAKE_CURRENT_BINARY_DIR}")
  target_sources(${RADIO_APP} PRIVATE components/browser/audio.c src/platform/audio/web_audio.c src/platform/audio/web_linux.c src/platform/audio/web_pcm.c src/platform/tuner/tuner_pcm.c src/platform/media/cd_audio.c src/platform/media/sd_audio.c src/platform/media/local_pcm.c src/platform/video/local_worker.c src/platform/video/scanout.c src/platform/video/mpv.c src/services/video/mpv_protocol.c src/platform/audio/bt_output.c src/platform/storage/station_cache.c src/platform/storage/preferences_writer.c)
  target_include_directories(${RADIO_APP} PRIVATE "${RADIO_MEDIA_ROOT}/include")
  target_include_directories(${RADIO_APP} PRIVATE "${RADIO_TINYALSA_ROOT}/include")
  target_link_libraries(${RADIO_APP} PRIVATE radio_web_decode)
  target_sources(${RADIO_APP} PRIVATE src/platform/connected/connected_runner.c
    src/platform/connected/ota.c
    src/platform/connected/support.c
    src/platform/connected/youtube.c
    src/platform/connected/sync.c src/platform/connected/connected_jobs.c components/browser/connected_launch.c)
  set(staging_script "${CMAKE_CURRENT_SOURCE_DIR}/components/browser/staging_trust.py")
  set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${staging_script}")
  file(READ "${staging_script}" staging_bytes HEX)
  string(REGEX REPLACE "(..)" "0x\\1," staging_bytes "${staging_bytes}")
  file(WRITE "${CMAKE_CURRENT_BINARY_DIR}/staging_trust.inc" "${staging_bytes}\n")
  foreach(control bridge cdp url)
    set(control_source "${CMAKE_CURRENT_SOURCE_DIR}/components/browser/${control}.py")
    set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${control_source}")
    file(READ "${control_source}" control_bytes HEX)
    string(REGEX REPLACE "(..)" "0x\\1," control_bytes "${control_bytes}")
    file(WRITE "${CMAKE_CURRENT_BINARY_DIR}/youtube_${control}.inc" "${control_bytes}\n")
  endforeach()
  target_include_directories(${RADIO_APP} PRIVATE "${CMAKE_CURRENT_BINARY_DIR}")
  target_link_libraries(${RADIO_APP} PRIVATE radio_connected radio_web_decode)
else()
  set(RADIO_APP radio4g-sim)
  add_executable(${RADIO_APP} src/platform/simulator.c
    src/platform/simulator/events.c
    src/platform/simulator/budget.c
    src/platform/simulator/navigation.c
    src/platform/simulator/media.c
    src/platform/simulator/devices.c
    src/platform/simulator/browser.c src/platform/simulator/sdl_controls.c
    src/platform/connectivity/network_runner.c src/services/simulation/mock_bluetooth.c)
  target_link_libraries(${RADIO_APP} PRIVATE radio_web_decode)
endif()
target_link_libraries(${RADIO_APP} PRIVATE radio_view radio_mock radio_application radio_app_runners radio_browser_session)
foreach(target radio_core radio_mock radio_view ${RADIO_APP})
  target_compile_options(${target} PRIVATE -Wall -Wextra -Wpedantic -Werror)
endforeach()

if(RADIO_UI_LINUX)
  option(RADIO_CONNECTED_RAM_BENCH "Enable connected services in timed FM hardware sessions on a read-only bench" OFF)
  if(RADIO_CONNECTED_RAM_BENCH)
    set_property(SOURCE src/platform/linux_main.c APPEND PROPERTY COMPILE_DEFINITIONS RADIO_CONNECTED_RAM_BENCH=1)
  endif()
  set(RADIO_WAYLAND_IMAGE "" CACHE FILEPATH "Verified bench Wayland SquashFS")
  set(video_hash 9e341838a94033da1960543c65a451d6572ac7fd9e32353c33471d2817334fe1)
  set(video_size 261873664)
  if(RADIO_WAYLAND_IMAGE)
    file(SHA256 "${RADIO_WAYLAND_IMAGE}" video_hash)
    file(SIZE "${RADIO_WAYLAND_IMAGE}" video_size)
    set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${RADIO_WAYLAND_IMAGE}")
  endif()
  add_library(radio_youtube_launcher STATIC components/browser/launcher.c components/browser/loop-mount.c)
  target_compile_definitions(radio_youtube_launcher PRIVATE RADIO_BROWSER_EMBEDDED)
  target_compile_options(radio_youtube_launcher PRIVATE -Wall -Wextra -Wpedantic -Werror)
  target_link_libraries(${RADIO_APP} PRIVATE radio_youtube_launcher)
  target_sources(${RADIO_APP} PRIVATE components/browser/wayland_runtime.c)
  target_compile_definitions(${RADIO_APP} PRIVATE VIDEO_RUNTIME_SHA256="${video_hash}" VIDEO_RUNTIME_BYTES=${video_size})
endif()
