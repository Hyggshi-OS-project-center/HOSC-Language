cmake_minimum_required(VERSION 3.20)

project(hosc_language C)

set(CMAKE_C_STANDARD 11)
set(CMAKE_C_STANDARD_REQUIRED ON)
set(CMAKE_C_EXTENSIONS OFF)

# Keep executable locations stable across generators and operating systems.
# CMake appends the platform executable suffix itself (for example, `.exe` on
# Windows), so callers must never hard-code it.
set(CMAKE_RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/bin")
set(CMAKE_ARCHIVE_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/lib")
set(CMAKE_LIBRARY_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/lib")

# Multi-configuration generators (Visual Studio and Xcode) need per-config
# output locations as well.
foreach(config Debug Release RelWithDebInfo MinSizeRel)
  string(TOUPPER "${config}" config_upper)
  set(CMAKE_RUNTIME_OUTPUT_DIRECTORY_${config_upper} "${CMAKE_BINARY_DIR}/bin/${config}")
  set(CMAKE_ARCHIVE_OUTPUT_DIRECTORY_${config_upper} "${CMAKE_BINARY_DIR}/lib/${config}")
  set(CMAKE_LIBRARY_OUTPUT_DIRECTORY_${config_upper} "${CMAKE_BINARY_DIR}/lib/${config}")
endforeach()

option(HOSC_BUILD_TESTS "Build HOSC tests" ON)
option(HOSC_BUILD_CEF_BROWSER "Build the HOSC browser when a CEF binary distribution is configured" ON)
set(CEF_ROOT "$ENV{CEF_ROOT}" CACHE PATH "Path to a CEF binary distribution")

if(HOSC_BUILD_CEF_BROWSER AND CEF_ROOT)
  include(CheckLanguage)
  check_language(CXX)
  if(CMAKE_CXX_COMPILER)
    enable_language(CXX)
    set(CMAKE_CXX_STANDARD 20)
    set(CMAKE_CXX_STANDARD_REQUIRED ON)
  else()
    message(WARNING "CEF browser requested, but no C++ compiler is available")
  endif()
elseif(HOSC_BUILD_CEF_BROWSER)
  message(STATUS "CEF_ROOT is not set; skipping hosc_browser")
endif()

add_subdirectory(compiler)
add_subdirectory(vm)
if(HOSC_BUILD_CEF_BROWSER AND CEF_ROOT AND CMAKE_CXX_COMPILER)
  if(EXISTS "${CMAKE_SOURCE_DIR}/browser/CMakeLists.txt")
    add_subdirectory(browser)
  else()
    message(WARNING "CEF_ROOT is set, but browser/CMakeLists.txt is absent; skipping hosc_browser")
  endif()
endif()
add_subdirectory(runtime)
add_subdirectory(cli)
add_subdirectory(bootstrap)
add_subdirectory(framework)

if(HOSC_BUILD_TESTS)
  enable_testing()
  add_subdirectory(tests)
endif()
