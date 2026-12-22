add_custom_command(OUTPUT ${CMAKE_CURRENT_BINARY_DIR}/country_flags.c
  COMMAND ${Python3_EXECUTABLE} ${CMAKE_CURRENT_SOURCE_DIR}/scripts/build/embed-web-ca.py
    ${CMAKE_CURRENT_SOURCE_DIR}/src/ui/assets/country-flags.bin
    ${CMAKE_CURRENT_BINARY_DIR}/country_flags.c radio_flag_data
  DEPENDS src/ui/assets/country-flags.bin scripts/build/embed-web-ca.py)
add_library(radio_view src/ui/widgets/country_flag.c ${CMAKE_CURRENT_BINARY_DIR}/country_flags.c src/ui/view.c
    src/ui/input/actions.c
    src/ui/widgets/buttons.c
    src/ui/screens/media.c
    src/ui/screens/radio.c
    src/ui/screens/settings.c
    src/ui/screens/equalizer.c
    src/ui/navigation/home.c
    src/ui/presentation/station.c src/ui/screens/personal.c src/ui/screens/camera_view.c src/ui/screens/microphone_view.c src/ui/theme/theme.c src/ui/input/touch_probe.c src/ui/widgets/form.c src/ui/widgets/carousel.c src/ui/widgets/station_carousel.c
  components/browser/view.c
  "${RADIO_DEPS_DIR}/radio_font_18.c"
  "${RADIO_DEPS_DIR}/radio_font_21.c"
  "${RADIO_DEPS_DIR}/radio_font_28.c")
target_link_libraries(radio_view PUBLIC radio_core radio_web radio_sd_catalog radio_bluetooth radio_camera radio_microphone radio_application lvgl)
target_link_libraries(radio_view PRIVATE radio_connected)
if(NOT RADIO_UI_LINUX)
  target_compile_definitions(radio_browser_session PRIVATE RADIO_BROWSER_SCRIPT_PATH="${CMAKE_CURRENT_SOURCE_DIR}/components/browser/bridge.py")
endif()
