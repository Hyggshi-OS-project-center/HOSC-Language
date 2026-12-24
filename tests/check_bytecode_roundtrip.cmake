set(bytecode "${CMAKE_CURRENT_BINARY_DIR}/hosc_roundtrip.hbc")
execute_process(
  COMMAND "${HOSC_EXECUTABLE}" build "${SOURCE_FILE}" -o "${bytecode}"
  OUTPUT_VARIABLE build_output
  ERROR_VARIABLE build_error
  RESULT_VARIABLE build_code
)
if(NOT build_code EQUAL 0)
  file(REMOVE "${bytecode}")
  message(FATAL_ERROR "Stage 0 bytecode build failed (${build_code}):\n${build_error}")
endif()
file(READ "${bytecode}" magic LIMIT 4)
if(NOT magic STREQUAL "HBC1")
  file(REMOVE "${bytecode}")
  message(FATAL_ERROR "writer did not emit HBC1 portable bytecode")
endif()
execute_process(
  COMMAND "${HVM_HOST}" "${bytecode}"
  OUTPUT_VARIABLE actual
  ERROR_VARIABLE run_error
  RESULT_VARIABLE run_code
)
file(REMOVE "${bytecode}")
file(READ "${EXPECTED_FILE}" expected)
string(REPLACE "\r\n" "\n" actual "${actual}")
string(REPLACE "\r\n" "\n" expected "${expected}")
if(NOT run_code EQUAL 0 OR NOT actual STREQUAL expected)
  message(FATAL_ERROR "HBC1 round trip failed (${run_code}):\n${actual}\n${run_error}")
endif()
