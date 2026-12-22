set(RADIO_DEPS_DIR "" CACHE PATH "Verified archives and generated fonts")
if(NOT EXISTS "${RADIO_DEPS_DIR}/radio_font_21.c")
  message(FATAL_ERROR "Run scripts/development/prepare.ps1 first; set RADIO_DEPS_DIR to its output directory")
endif()
# Keep diagnostics reproducible across two different local build directories.
add_compile_options("-ffile-prefix-map=${CMAKE_BINARY_DIR}=/radio4g/build"
  "-ffile-prefix-map=${CMAKE_CURRENT_SOURCE_DIR}=/radio4g/src"
  "-ffile-prefix-map=${RADIO_DEPS_DIR}=/radio4g/deps")
if(NOT RADIO_UI_LINUX)
set(SDL_SHARED OFF CACHE BOOL "" FORCE)
set(SDL_STATIC ON CACHE BOOL "" FORCE)
set(SDL_TEST OFF CACHE BOOL "" FORCE)
set(SDL_TESTS OFF CACHE BOOL "" FORCE)
set(SDL_AUDIO OFF CACHE BOOL "" FORCE)
set(SDL_JOYSTICK OFF CACHE BOOL "" FORCE)
set(SDL_HAPTIC OFF CACHE BOOL "" FORCE)
set(SDL_SENSOR OFF CACHE BOOL "" FORCE)
set(SDL_WAYLAND OFF CACHE BOOL "" FORCE)
set(SDL_OPENGL OFF CACHE BOOL "" FORCE)
set(SDL_OPENGLES OFF CACHE BOOL "" FORCE)
set(SDL_VULKAN OFF CACHE BOOL "" FORCE)
FetchContent_Declare(sdl
  URL "${RADIO_DEPS_DIR}/SDL2-2.30.0.tar.gz"
  URL_HASH SHA256=36e2e41557e0fa4a1519315c0f5958a87ccb27e25c51776beb6f1239526447b0
  DOWNLOAD_EXTRACT_TIMESTAMP TRUE)
FetchContent_MakeAvailable(sdl)
endif()
set(LV_BUILD_CONF_PATH "${CMAKE_CURRENT_SOURCE_DIR}/config/lv_conf.h" CACHE PATH "" FORCE)
set(CONFIG_LV_BUILD_DEMOS OFF CACHE BOOL "" FORCE)
set(CONFIG_LV_BUILD_EXAMPLES OFF CACHE BOOL "" FORCE)
set(CONFIG_LV_USE_THORVG_INTERNAL OFF CACHE BOOL "" FORCE)
FetchContent_Declare(lvgl
  URL "${RADIO_DEPS_DIR}/lvgl-9.3.0.tar.gz"
  URL_HASH SHA256=4933becfd3603b29158a5d04138139582836ef2bc17beb6c39dccda9cb0d32e7
  DOWNLOAD_EXTRACT_TIMESTAMP TRUE)
FetchContent_MakeAvailable(lvgl)
