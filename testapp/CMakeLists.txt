cmake_minimum_required(VERSION 3.20)
project(testapp LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

if(MSVC)
  # Allow user override; default to /MD (DLL runtime)
  if(NOT DEFINED CMAKE_MSVC_RUNTIME_LIBRARY)
    set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreadedDLL$<$<CONFIG:Debug>:Debug>")
  endif()
endif()

include_directories(
  src
  ${CMAKE_SOURCE_DIR}/include
)

file(GLOB_RECURSE SRC_FILES
  src/*.cpp
)

add_executable(testapp ${SRC_FILES})

# Prefer system-installed ViGEmClient over vendored .lib
find_path(VIGEM_INCLUDE_DIR NAMES ViGEm/Client.h)
find_library(VIGEM_LIB NAMES ViGEmClient)

if(NOT VIGEM_INCLUDE_DIR OR NOT VIGEM_LIB)
  message(FATAL_ERROR "ViGEm not found. Install ViGEmBus SDK or specify VIGEM_INCLUDE_DIR and VIGEM_LIB.")
endif()

# SimpleBLE (portable BLE backend)
# Try both lowercase and capitalized package names to support different distributors.
set(_SIMPLEBLE_HINT_DIRS
  ${SIMPLEBLE_DIR}
  ${SIMPLEBLE_DIR}/lib/cmake/simpleble
  ${SIMPLEBLE_DIR}/lib/cmake/SimpleBLE
  ${SIMPLEBLE_DIR}/cmake
)

find_package(simpleble CONFIG QUIET HINTS ${_SIMPLEBLE_HINT_DIRS})
if(NOT TARGET simpleble::simpleble)
  find_package(SimpleBLE CONFIG QUIET HINTS ${_SIMPLEBLE_HINT_DIRS})
endif()

# Fallback: manual include/lib if no config package is found
if(NOT TARGET simpleble::simpleble)
  if(NOT SIMPLEBLE_INCLUDE_DIR)
    find_path(SIMPLEBLE_INCLUDE_DIR
      NAMES simpleble/Adapter.h
      HINTS
        ${SIMPLEBLE_DIR}/include
        ${SIMPLEBLE_DIR}/inc
        ${SIMPLEBLE_DIR}
    )
  endif()

  if(NOT SIMPLEBLE_LIB)
    find_library(SIMPLEBLE_LIB
      NAMES simpleble SimpleBLE
      HINTS
        ${SIMPLEBLE_DIR}/lib
        ${SIMPLEBLE_DIR}/lib64
        ${SIMPLEBLE_DIR}
    )
  endif()

  # Optional C API static lib often shipped alongside C++ lib
  if(NOT SIMPLEBLE_C_LIB)
    find_library(SIMPLEBLE_C_LIB
      NAMES simpleble-c SimpleBLE-c
      HINTS
        ${SIMPLEBLE_DIR}/lib
        ${SIMPLEBLE_DIR}/lib64
        ${SIMPLEBLE_DIR}
    )
  endif()

  if(SIMPLEBLE_INCLUDE_DIR AND SIMPLEBLE_LIB)
    add_library(simpleble::simpleble STATIC IMPORTED)
    set_target_properties(simpleble::simpleble PROPERTIES
      IMPORTED_LOCATION ${SIMPLEBLE_LIB}
      INTERFACE_INCLUDE_DIRECTORIES ${SIMPLEBLE_INCLUDE_DIR}
    )
  else()
    message(FATAL_ERROR "SimpleBLE not found. Provide SIMPLEBLE_DIR (root of the extracted release) or SIMPLEBLE_INCLUDE_DIR and SIMPLEBLE_LIB.")
  endif()
endif()

target_include_directories(testapp PRIVATE ${VIGEM_INCLUDE_DIR})
target_link_libraries(testapp
    PRIVATE
        setupapi
        hid
        ${VIGEM_LIB}
        simpleble::simpleble
)

if(WIN32)
  # Extra system libs commonly required by SimpleBLE on Windows
  target_link_libraries(testapp PRIVATE BluetoothApis Bthprops concrt)
endif()

# If SimpleBLE C API lib is present, link it as well
if(SIMPLEBLE_C_LIB)
  target_link_libraries(testapp PRIVATE ${SIMPLEBLE_C_LIB})
endif()

if(MSVC)
  target_compile_options(testapp PRIVATE /W3 /permissive-)
else()
  target_compile_options(testapp PRIVATE -Wall -Wextra -pedantic)
endif()
