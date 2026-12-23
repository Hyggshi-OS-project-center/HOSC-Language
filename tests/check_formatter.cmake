execute_process(
  COMMAND "${HOSC_EXECUTABLE}" fmt "${SOURCE_FILE}" -o "${OUTPUT_FILE}"
  RESULT_VARIABLE format_result
  OUTPUT_QUIET
  ERROR_VARIABLE format_error
)
if(NOT format_result EQUAL 0)
  message(FATAL_ERROR "formatter failed: ${format_error}")
endif()

execute_process(
  COMMAND "${CMAKE_COMMAND}" -E compare_files --ignore-eol "${OUTPUT_FILE}" "${EXPECTED_FILE}"
  RESULT_VARIABLE compare_result
)
if(NOT compare_result EQUAL 0)
  message(FATAL_ERROR "formatter output differs from expected output")
endif()

execute_process(
  COMMAND "${HOSC_EXECUTABLE}" fmt "${OUTPUT_FILE}" --check
  RESULT_VARIABLE check_result
  ERROR_VARIABLE check_error
)
if(NOT check_result EQUAL 0)
  message(FATAL_ERROR "formatted output is not stable: ${check_error}")
endif()
