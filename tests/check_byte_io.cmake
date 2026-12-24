set(fixture "${CMAKE_CURRENT_BINARY_DIR}/hosc_byte_io_fixture.bin")
execute_process(
  COMMAND "${HOSC_EXECUTABLE}" run "${SOURCE_FILE}"
  WORKING_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}"
  OUTPUT_VARIABLE denied_output
  ERROR_VARIABLE denied_error
  RESULT_VARIABLE denied_code
)
if(denied_code EQUAL 0)
  message(FATAL_ERROR "byte file natives unexpectedly worked without --allow-files")
endif()

execute_process(
  COMMAND "${HOSC_EXECUTABLE}" run "${SOURCE_FILE}" --allow-files
  WORKING_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}"
  OUTPUT_VARIABLE actual
  ERROR_VARIABLE allowed_error
  RESULT_VARIABLE allowed_code
)
file(REMOVE "${fixture}")
file(READ "${EXPECTED_FILE}" expected)
string(REPLACE "\r\n" "\n" actual "${actual}")
string(REPLACE "\r\n" "\n" expected "${expected}")
if(NOT allowed_code EQUAL 0 OR NOT actual STREQUAL expected)
  message(FATAL_ERROR "allowed byte I/O exit ${allowed_code}, output:\n${actual}\n${allowed_error}")
endif()
