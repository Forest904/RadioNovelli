execute_process(COMMAND "${SIMULATOR}" --fault-test "${OUTPUT}"
  RESULT_VARIABLE status OUTPUT_VARIABLE log ERROR_VARIABLE errors TIMEOUT 20)
if(NOT status STREQUAL "1" OR NOT log MATCHES "FAULT_TEST_PASS" OR
   NOT log MATCHES "SIM_CLEANUP_FAILED" OR log MATCHES "SIM_CLEANUP_OK")
  message(FATAL_ERROR "Unexpected fault exit: ${status}\n${log}\n${errors}")
endif()
message(STATUS "Verified fault UI and explicit unsuccessful cleanup exit")
