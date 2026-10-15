# One build identity shared by UI, Camera and Microphone. No binary patching.
set(RADIO_DEVICE_CID "150100384753443452137c5b58e83400" CACHE STRING "Observed eMMC CID")
set(RADIO_MEDIA_UUID "2050957e-f703-4505-9f4c-41047bf8f2c6" CACHE STRING "Observed p4 UUID")
string(LENGTH "${RADIO_DEVICE_CID}" cid_length)
string(REPLACE "-" "" uuid_hex "${RADIO_MEDIA_UUID}")
string(LENGTH "${uuid_hex}" uuid_length)
if(NOT cid_length EQUAL 32 OR NOT uuid_length EQUAL 32 OR
   NOT RADIO_DEVICE_CID MATCHES "^[0-9a-f]+$" OR NOT uuid_hex MATCHES "^[0-9a-f]+$")
  message(FATAL_ERROR "Invalid target identity")
endif()
set(RADIO_MEDIA_UUID_BYTES "")
foreach(offset RANGE 0 30 2)
  string(SUBSTRING "${uuid_hex}" ${offset} 2 byte)
  string(APPEND RADIO_MEDIA_UUID_BYTES "0x${byte},")
endforeach()
configure_file(cmake/device_identity.h.in generated/device_identity.h @ONLY)
include_directories("${CMAKE_CURRENT_BINARY_DIR}/generated")
file(WRITE "${CMAKE_CURRENT_BINARY_DIR}/device-identity.json"
  "{\"cid\":\"${RADIO_DEVICE_CID}\",\"p4_uuid\":\"${RADIO_MEDIA_UUID}\"}\n")
