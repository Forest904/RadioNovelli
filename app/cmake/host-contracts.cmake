find_package(Python3 REQUIRED COMPONENTS Interpreter)
foreach(test IN ITEMS eq_switch eq_response)
  add_executable(${test} tests/unit/${test}.c src/services/media/pcm_equalizer.c src/platform/audio/eq_settings.c)
  target_include_directories(${test} PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})
  target_compile_options(${test} PRIVATE -Wall -Wextra -Wpedantic -Werror -UNDEBUG)
  target_link_libraries(${test} PRIVATE m pthread)
  if(test STREQUAL "eq_response")
    add_test(NAME eq_response COMMAND "${Python3_EXECUTABLE}"
        "${CMAKE_CURRENT_SOURCE_DIR}/verification/eq-report.py"
        "$<TARGET_FILE:eq_response>" "${CMAKE_CURRENT_BINARY_DIR}/eq-report")
    foreach(level IN ITEMS web disc)
      add_test(NAME eq_response_${level} COMMAND "${Python3_EXECUTABLE}"
          "${CMAKE_CURRENT_SOURCE_DIR}/verification/eq-report.py"
          "$<TARGET_FILE:eq_response>" "${CMAKE_CURRENT_BINARY_DIR}/eq-report-${level}"
          --input ${level})
    endforeach()
  else()
    add_test(NAME ${test} COMMAND ${test})
  endif()
endforeach()

# The ownership fault test also runs in the full host suite.
add_executable(bt-owner-test tests/contracts/bt_owner_test.c src/platform/audio/bt_output.c)
target_include_directories(bt-owner-test PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})
target_compile_options(bt-owner-test PRIVATE -Wall -Wextra -Wpedantic -Werror -UNDEBUG)
target_link_options(bt-owner-test PRIVATE -Wl,--wrap=posix_spawn,--wrap=waitpid)
target_link_libraries(bt-owner-test PRIVATE pthread)
add_test(NAME bt-owner-contract COMMAND bt-owner-test)

add_executable(playback-stress tests/stress/playback.c src/core/player/player.c src/core/resources/resources.c)
target_include_directories(playback-stress PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})
target_compile_options(playback-stress PRIVATE -Wall -Wextra -Wpedantic -Werror -UNDEBUG)
add_test(NAME playback-stress COMMAND playback-stress)

function(host_contract name)
  add_executable(${name} tests/contracts/${name}_test.c ${ARGN})
  target_include_directories(${name} PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})
  target_compile_options(${name} PRIVATE -Wall -Wextra -Wpedantic -Werror -UNDEBUG)
  target_link_libraries(${name} PRIVATE pthread)
  add_test(NAME ${name} COMMAND ${name})
endfunction()
host_contract(video_session src/core/video/session.c src/core/resources/resources.c)

if(NOT RADIO_HOST_CONTRACTS_ONLY)
  return()
endif()

host_contract(lifecycle src/application/lifecycle/lifecycle.c)
host_contract(resources src/core/resources/resources.c src/core/player/player.c)
host_contract(player_async src/core/player/player.c src/core/resources/resources.c)
host_contract(persistent_state ${RADIO_STORE_SOURCES})
host_contract(personal src/platform/storage/personal_store.c ${RADIO_STORE_SOURCES}
  src/core/preferences/personal.c src/core/system/form.c src/core/connectivity/cellular.c src/core/system/time_policy.c src/application/persistence/radio_favorites.c)
target_link_options(personal PRIVATE -Wl,--wrap=fsync,--wrap=write)
host_contract(bt_output src/platform/audio/bt_output.c src/platform/workers/child_reap.c src/core/system/controls.c
  src/core/system/input.c src/core/player/player.c src/core/resources/resources.c)
target_compile_definitions(bt_output PRIVATE RADIO_APLAY_PATH="/proc/self/exe")
add_test(NAME ota-selection COMMAND ${Python3_EXECUTABLE} ${CMAKE_CURRENT_SOURCE_DIR}/tests/contracts/persistent_test.py)
