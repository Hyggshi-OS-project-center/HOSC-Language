add_library(hvm STATIC
  src/object/value.c
  src/object/object.c
  src/object/string.c
  src/memory/gc_mark_sweep.c
  src/native/native_registry.c
  src/native/stdlib.c
  src/native/json.c
  src/native/http.c
  src/native/tasks_natives.c
  src/core/tasks.c
  src/bytecode/loader.c
  src/core/call_frame.c
  src/core/dispatch.c
  src/core/interpreter_loop.c
  src/core/vm.c
)

target_include_directories(hvm
  PUBLIC
    ${CMAKE_CURRENT_SOURCE_DIR}/include
    ${CMAKE_SOURCE_DIR}/compiler/include
)

if(UNIX)
  target_link_libraries(hvm PUBLIC m)
endif()

if(WIN32)
  target_link_libraries(hvm PUBLIC winmm)
endif()

# http.get/http.post need libcurl; without it they report a clear runtime error.
find_package(CURL QUIET)
if(CURL_FOUND)
  target_compile_definitions(hvm PRIVATE HOSC_HAS_CURL=1)
  target_link_libraries(hvm PUBLIC CURL::libcurl)
else()
  message(STATUS "libcurl not found: HOSC is built without HTTP support")
endif()
