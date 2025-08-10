cmake_minimum_required(VERSION 3.20)
project(testapp LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

if(MSVC)
  set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")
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

target_include_directories(testapp PRIVATE ${VIGEM_INCLUDE_DIR})
target_link_libraries(testapp
    PRIVATE
        setupapi
        hid
        ${VIGEM_LIB}
        windowsapp
)

if(MSVC)
  target_compile_options(testapp PRIVATE /W3 /permissive-)
else()
  target_compile_options(testapp PRIVATE -Wall -Wextra -pedantic)
endif()
