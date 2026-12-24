set(bytecode "${REPO_DIR}/compiler1-output.hbc")
set(input "${REPO_DIR}/compiler1-input.hosc")
foreach(case_name IN LISTS CASE_NAMES)
  file(READ "${CORPUS_DIR}/${case_name}.hosc" source_text)
  file(WRITE "${input}" "${source_text}")
  file(REMOVE "${bytecode}")
  execute_process(
    COMMAND "${HOSC_EXECUTABLE}" run "${COMPILER1_SOURCE}" --allow-files
    WORKING_DIRECTORY "${REPO_DIR}"
    OUTPUT_VARIABLE compiler_output
    ERROR_VARIABLE compiler_error
    RESULT_VARIABLE compiler_code
  )
  if(NOT compiler_code EQUAL 0 OR NOT EXISTS "${bytecode}")
    file(REMOVE "${input}" "${bytecode}")
    message(FATAL_ERROR "Compiler1 case ${case_name} failed (${compiler_code}):\n${compiler_output}\n${compiler_error}")
  endif()
  execute_process(
    COMMAND "${HVM_HOST}" "${bytecode}"
    WORKING_DIRECTORY "${REPO_DIR}"
    OUTPUT_VARIABLE actual
    ERROR_VARIABLE run_error
    RESULT_VARIABLE run_code
  )
  file(READ "${CORPUS_DIR}/${case_name}.expected" expected)
  string(REPLACE "\r\n" "\n" actual "${actual}")
  string(REPLACE "\r\n" "\n" expected "${expected}")
  if(NOT run_code EQUAL 0 OR NOT actual STREQUAL expected)
    file(REMOVE "${input}" "${bytecode}")
    message(FATAL_ERROR "Compiler1 bytecode case ${case_name} failed (${run_code}):\n${actual}\n${run_error}")
  endif()
endforeach()
file(READ "${CORPUS_DIR}/unsupported_literal.hosc" invalid_source)
file(WRITE "${input}" "${invalid_source}")
execute_process(
  COMMAND "${HOSC_EXECUTABLE}" run "${COMPILER1_SOURCE}" --allow-files
  WORKING_DIRECTORY "${REPO_DIR}"
  OUTPUT_VARIABLE invalid_output
  ERROR_VARIABLE invalid_error
  RESULT_VARIABLE invalid_code
)
file(REMOVE "${input}" "${bytecode}")
if(invalid_code EQUAL 0 OR NOT "${invalid_output}${invalid_error}" MATCHES "Compiler1:3:[0-9]+: arithmetic operands must be integers")
  message(FATAL_ERROR "Compiler1 semantic diagnostic was not located:\n${invalid_output}\n${invalid_error}")
endif()
file(READ "${CORPUS_DIR}/bad_helper_arity.hosc" invalid_source)
file(WRITE "${input}" "${invalid_source}")
execute_process(
  COMMAND "${HOSC_EXECUTABLE}" run "${COMPILER1_SOURCE}" --allow-files
  WORKING_DIRECTORY "${REPO_DIR}"
  OUTPUT_VARIABLE invalid_output
  ERROR_VARIABLE invalid_error
  RESULT_VARIABLE invalid_code
)
file(REMOVE "${input}" "${bytecode}")
if(invalid_code EQUAL 0 OR NOT "${invalid_output}${invalid_error}" MATCHES "helper call argument count does not match parameters")
  message(FATAL_ERROR "Compiler1 helper arity check failed:\n${invalid_output}\n${invalid_error}")
endif()

file(READ "${CORPUS_DIR}/parser_variables.hosc" parser_source)
file(WRITE "${input}" "${parser_source}")
execute_process(
  COMMAND "${HOSC_EXECUTABLE}" run "${COMPILER1_SOURCE}" --allow-files
  WORKING_DIRECTORY "${REPO_DIR}"
  OUTPUT_VARIABLE parser_output
  ERROR_VARIABLE parser_error
  RESULT_VARIABLE parser_code
)
file(REMOVE "${input}" "${bytecode}")
if(parser_code EQUAL 0 OR NOT "${parser_output}${parser_error}" MATCHES "variable_declaration parsed into AST")
  message(FATAL_ERROR "Compiler1 variable declaration did not reach semantic analysis:\n${parser_output}\n${parser_error}")
endif()

file(READ "${CORPUS_DIR}/parser_general_call.hosc" parser_source)
file(WRITE "${input}" "${parser_source}")
execute_process(
  COMMAND "${HOSC_EXECUTABLE}" run "${COMPILER1_SOURCE}" --allow-files
  WORKING_DIRECTORY "${REPO_DIR}"
  OUTPUT_VARIABLE parser_output
  ERROR_VARIABLE parser_error
  RESULT_VARIABLE parser_code
)
file(REMOVE "${input}" "${bytecode}")
if(parser_code EQUAL 0 OR NOT "${parser_output}${parser_error}" MATCHES "function call expression is parsed but not yet supported by semantic analysis")
  message(FATAL_ERROR "Compiler1 nested function call did not reach semantic analysis:\n${parser_output}\n${parser_error}")
endif()
