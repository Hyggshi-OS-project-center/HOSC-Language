execute_process(COMMAND "${HOSC_EXECUTABLE}" run "${SOURCE_FILE}"
  OUTPUT_VARIABLE actual RESULT_VARIABLE code)
file(READ "${EXPECTED_FILE}" expected)
string(REPLACE "\r\n" "\n" actual "${actual}")
string(REPLACE "\r\n" "\n" expected "${expected}")
if(NOT code EQUAL 0 OR NOT actual STREQUAL expected)
  message(FATAL_ERROR "exit ${code}, output:\n${actual}")
endif()
