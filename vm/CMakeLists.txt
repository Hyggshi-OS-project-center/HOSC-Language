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
option(HOSC_ENABLE_CURL "Enable HTTP natives through libcurl when available" ON)
if(HOSC_ENABLE_CURL)
  find_package(CURL QUIET)
endif()
if(HOSC_ENABLE_CURL AND CURL_FOUND)
  target_compile_definitions(hvm PRIVATE HOSC_HAS_CURL=1)
  # FindCURL's imported target can omit transitive dependencies when it resolves
  # to libcurl.a. Add pkg-config's static dependency list after the archive.
  if(CURL_LIBRARY_RELEASE MATCHES "\\.a$" OR CURL_LIBRARIES MATCHES "\\.a($|;)")
    find_package(PkgConfig QUIET)
    set(HOSC_CURL_STATIC_READY FALSE)
    if(PkgConfig_FOUND)
      execute_process(
        COMMAND ${PKG_CONFIG_EXECUTABLE} --static --libs libcurl
        RESULT_VARIABLE HOSC_CURL_PC_RESULT
        OUTPUT_VARIABLE HOSC_CURL_STATIC_LIBS
        OUTPUT_STRIP_TRAILING_WHITESPACE
      )
      if(HOSC_CURL_PC_RESULT EQUAL 0)
        separate_arguments(HOSC_CURL_STATIC_LIBS NATIVE_COMMAND "${HOSC_CURL_STATIC_LIBS}")
        list(REMOVE_ITEM HOSC_CURL_STATIC_LIBS "-lcurl")
        set(HOSC_CURL_STATIC_READY TRUE)
        foreach(link_arg IN LISTS HOSC_CURL_STATIC_LIBS)
          if(link_arg MATCHES "^-l:(.+)$")
            set(dep_name "${CMAKE_MATCH_1}")
            find_library(dep_path NAMES "${dep_name}")
            if(NOT dep_path)
              set(HOSC_CURL_STATIC_READY FALSE)
            endif()
            unset(dep_path CACHE)
          elseif(link_arg MATCHES "^-l(.+)$")
            set(dep_name "${CMAKE_MATCH_1}")
            find_library(dep_path NAMES "${dep_name}")
            if(NOT dep_path)
              set(HOSC_CURL_STATIC_READY FALSE)
            endif()
            unset(dep_path CACHE)
          endif()
        endforeach()
      endif()
    endif()
    if(HOSC_CURL_STATIC_READY)
      target_link_libraries(hvm PUBLIC CURL::libcurl ${HOSC_CURL_STATIC_LIBS})
    else()
      # Some distributions ship a static curl archive but omit one or more
      # private dependency packages from the development image. Prefer a usable
      # shared curl in that case so the default project build remains portable.
      find_library(HOSC_CURL_SHARED_LIBRARY NAMES curl)
      if(HOSC_CURL_SHARED_LIBRARY AND NOT HOSC_CURL_SHARED_LIBRARY MATCHES "\\.a$")
        message(WARNING "Static libcurl dependencies are incomplete; using shared libcurl. Set HOSC_ENABLE_CURL=OFF to disable HTTP support.")
        target_link_libraries(hvm PUBLIC "${HOSC_CURL_SHARED_LIBRARY}")
      else()
        message(FATAL_ERROR "Static libcurl dependencies are incomplete and no shared libcurl is available. Install the dependencies, or configure with -DHOSC_ENABLE_CURL=OFF.")
      endif()
    endif()
  endif()
  if(NOT (CURL_LIBRARY_RELEASE MATCHES "\\.a$" OR CURL_LIBRARIES MATCHES "\\.a($|;)"))
    target_link_libraries(hvm PUBLIC CURL::libcurl)
  endif()
else()
  message(STATUS "libcurl disabled or not found: HOSC is built without HTTP support")
endif()
