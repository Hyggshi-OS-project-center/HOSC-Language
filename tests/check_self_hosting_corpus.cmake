foreach(case_name IN LISTS CASE_NAMES)
  set(source "${CORPUS_DIR}/${case_name}.hosc")
  set(expected_file "${CORPUS_DIR}/${case_name}.expected")
  execute_process(
    COMMAND "${HOSC_EXECUTABLE}" run "${source}"
    OUTPUT_VARIABLE actual
    ERROR_VARIABLE error_text
    RESULT_VARIABLE code
  )
  file(READ "${expected_file}" expected)
  string(REPLACE "\r\n" "\n" actual "${actual}")
  string(REPLACE "\r\n" "\n" expected "${expected}")
  if(NOT code EQUAL 0 OR NOT actual STREQUAL expected)
    message(FATAL_ERROR "Stage 0 corpus case ${case_name} failed (${code}):\n${actual}\n${error_text}")
  endif()
endforeach()
