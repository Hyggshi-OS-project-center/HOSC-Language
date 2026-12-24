add_executable(security_regression
  security_regression.c
)

target_link_libraries(security_regression PRIVATE hvm hosc_compiler)

add_test(
  NAME security_regression
  COMMAND security_regression
)

add_executable(compiler_regression compiler_regression.c)
target_link_libraries(compiler_regression PRIVATE hosc_compiler)
add_test(NAME compiler_regression COMMAND compiler_regression)


add_test(
  NAME hosc_version
  COMMAND hosc version
)

add_test(
  NAME hosc_version_long_option
  COMMAND hosc --version
)

add_test(
  NAME hosc_run_hello
  COMMAND hosc run ${CMAKE_SOURCE_DIR}/framework/examples/Hello.hosc
)

add_test(
  NAME hosc_formatter_regression
  COMMAND ${CMAKE_COMMAND}
    -DHOSC_EXECUTABLE=$<TARGET_FILE:hosc>
    -DSOURCE_FILE=${CMAKE_CURRENT_SOURCE_DIR}/formatter_unformatted.hosc
    -DEXPECTED_FILE=${CMAKE_CURRENT_SOURCE_DIR}/formatter_expected.hosc
    -DOUTPUT_FILE=${CMAKE_CURRENT_BINARY_DIR}/formatter_output.hosc
    -P ${CMAKE_CURRENT_SOURCE_DIR}/check_formatter.cmake
)

# The browser scripts are optional and not present in every checkout.
if(EXISTS "${CMAKE_SOURCE_DIR}/browser/main.hosc")
  add_test(
    NAME hosc_check_browser_script
    COMMAND hosc check ${CMAKE_SOURCE_DIR}/browser/main.hosc
  )
endif()

add_test(
  NAME hosc_language_features
  COMMAND ${CMAKE_COMMAND}
    -DHOSC_EXECUTABLE=$<TARGET_FILE:hosc>
    -DSOURCE_FILE=${CMAKE_CURRENT_SOURCE_DIR}/language_features.hosc
    -DEXPECTED_FILE=${CMAKE_CURRENT_SOURCE_DIR}/language_features.expected
    -P ${CMAKE_CURRENT_SOURCE_DIR}/check_output.cmake
)

add_test(
  NAME hosc_standard_library
  COMMAND ${CMAKE_COMMAND}
    -DHOSC_EXECUTABLE=$<TARGET_FILE:hosc>
    -DSOURCE_FILE=${CMAKE_CURRENT_SOURCE_DIR}/stdlib.hosc
    -DEXPECTED_FILE=${CMAKE_CURRENT_SOURCE_DIR}/stdlib.expected
    -P ${CMAKE_CURRENT_SOURCE_DIR}/check_output.cmake
)
