# Use the existing pinned HTTP and TLS toolchains for the application worker.
set(radio_build_root "$ENV{RADIONOVELLI_BUILD_ROOT}")
if(NOT radio_build_root)
  set(radio_build_root "$ENV{HOME}/radionovelli-6.18")
endif()
set(RADIO_WIFI_PREFIX "${radio_build_root}/firmware/ui-prototype/wifi-r7/install"
    CACHE PATH "Pinned static Wi-Fi TLS toolchain")
if(CMAKE_CROSSCOMPILING)
  set(OPENSSL_ROOT_DIR "${RADIO_WIFI_PREFIX}")
  set(OPENSSL_INCLUDE_DIR "${OPENSSL_ROOT_DIR}/include")
  set(OPENSSL_SSL_LIBRARY "${OPENSSL_ROOT_DIR}/lib/libssl.a")
  set(OPENSSL_CRYPTO_LIBRARY "${OPENSSL_ROOT_DIR}/lib/libcrypto.a")
  execute_process(COMMAND "${CMAKE_NM}" -A "${OPENSSL_CRYPTO_LIBRARY}"
                  RESULT_VARIABLE radio_crypto_nm_result OUTPUT_VARIABLE radio_crypto_symbols
                  ERROR_QUIET)
  if(NOT radio_crypto_nm_result EQUAL 0 OR
     NOT radio_crypto_symbols MATCHES "threads_pthread\\.o:[^\n]* T CRYPTO_THREAD_lock_new(\n|$)")
    message(FATAL_ERROR "OpenSSL pthread locks required in ${OPENSSL_CRYPTO_LIBRARY}. Run components/wifi/build.sh or set RADIO_WIFI_PREFIX.")
  endif()
endif()
find_package(OpenSSL REQUIRED)
FetchContent_Declare(connected_json URL "${RADIO_DEPS_DIR}/cJSON-1.7.19.tar.gz"
  URL_HASH SHA256=7fa616e3046edfa7a28a32d5f9eacfd23f92900fe1f8ccd988c1662f30454562
  DOWNLOAD_EXTRACT_TIMESTAMP TRUE SOURCE_SUBDIR unused)
FetchContent_MakeAvailable(connected_json)
add_library(radio_connected_json STATIC "${connected_json_SOURCE_DIR}/cJSON.c")
target_include_directories(radio_connected_json PUBLIC "${connected_json_SOURCE_DIR}")
function(build_connected_curl)
  set(BUILD_TESTING OFF)
  set(BUILD_CURL_EXE OFF)
  set(BUILD_EXAMPLES OFF)
  set(BUILD_LIBCURL_DOCS OFF)
  set(BUILD_MISC_DOCS OFF)
  set(BUILD_SHARED_LIBS OFF)
  set(BUILD_STATIC_LIBS ON)
  set(CURL_USE_OPENSSL ON)
  set(CURL_USE_LIBPSL OFF)
  set(CURL_DISABLE_LDAP ON)
  set(CURL_DISABLE_LDAPS ON)
  set(HTTP_ONLY ON)
  set(CURL_DISABLE_INSTALL ON)
  set(CURL_USE_LIBSSH2 OFF)
  set(USE_LIBIDN2 OFF)
  set(USE_NGHTTP2 OFF)
  # curl declares these tri-state dependencies as CACHE STRING entries.
  foreach(codec IN ITEMS ZLIB BROTLI ZSTD)
    set(CURL_${codec} OFF CACHE STRING "Disable optional curl compression" FORCE)
  endforeach()
  set(CURL_USE_GSSAPI OFF)
  FetchContent_Declare(curl URL "${RADIO_DEPS_DIR}/curl-8.18.0.tar.xz"
    URL_HASH SHA256=40df79166e74aa20149365e11ee4c798a46ad57c34e4f68fd13100e2c9a91946
    DOWNLOAD_EXTRACT_TIMESTAMP TRUE)
  FetchContent_MakeAvailable(curl)
endfunction()
build_connected_curl()
add_custom_command(OUTPUT "${CMAKE_CURRENT_BINARY_DIR}/catalog-fold.inc"
  COMMAND python3 "${CMAKE_CURRENT_SOURCE_DIR}/scripts/build/compile-catalog-fold.py" "${CMAKE_CURRENT_BINARY_DIR}/catalog-fold.inc"
  DEPENDS scripts/build/compile-catalog-fold.py)
add_library(radio_connected STATIC src/services/connected/connected_http.c src/services/connected/connected_release.c src/services/connected/connected_client.c
  src/services/connected/support_report.c
  src/services/connected/web_directory_client.c
  src/services/connected/connected_catalog.c src/services/connected/connected_names.c "${CMAKE_CURRENT_BINARY_DIR}/catalog-fold.inc")
target_include_directories(radio_connected PRIVATE "${CMAKE_CURRENT_BINARY_DIR}")
target_include_directories(radio_connected PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}")
set(RADIO_CONNECTED_VERSION "connected-4" CACHE STRING "App version advertised to sync")
if(NOT RADIO_CONNECTED_VERSION MATCHES "^[A-Za-z0-9_.-]+$")
  message(FATAL_ERROR "Invalid connected application version")
endif()
target_compile_definitions(radio_connected PUBLIC RADIO_CONNECTED_VERSION="${RADIO_CONNECTED_VERSION}")
target_link_libraries(radio_connected PUBLIC radio_connected_json OpenSSL::Crypto CURL::libcurl radio_web pthread)
target_compile_options(radio_connected PRIVATE -Wall -Wextra -Werror)
