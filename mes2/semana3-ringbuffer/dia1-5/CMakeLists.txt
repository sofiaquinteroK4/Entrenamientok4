# =====================================================================
# ringbuffer — Month 2, Week 3: RingBuffer<T, N, Policy>.
# =====================================================================
#
# Same project skeleton as Week 2 (mes2/semana2-cmake/dia1-5), minus
# src/: RingBuffer is a template, so the library is header-only and has
# nothing to compile. Builds on its own:
#
#   mkdir build && cd build && cmake .. && cmake --build . && ctest
#
# and as part of the whole repo.

cmake_minimum_required(VERSION 3.18...3.28)

project(ringbuffer
  VERSION 0.1.0
  DESCRIPTION "Fixed-capacity ring buffer with a compile-time overflow policy"
  LANGUAGES CXX)

if(CMAKE_SOURCE_DIR STREQUAL PROJECT_SOURCE_DIR)
  set(RINGBUFFER_IS_TOP_LEVEL ON)
else()
  set(RINGBUFFER_IS_TOP_LEVEL OFF)
endif()

option(RINGBUFFER_BUILD_EXAMPLES "Build the demo in examples/" ON)
option(RINGBUFFER_BUILD_TESTS "Build the GoogleTest tests in tests/" ON)
option(RINGBUFFER_USE_SYSTEM_GTEST
  "Use an installed GoogleTest (find_package) instead of downloading it (FetchContent)" OFF)
option(RINGBUFFER_WARNINGS_AS_ERRORS "Treat compiler warnings as errors" OFF)

if(RINGBUFFER_IS_TOP_LEVEL)
  option(RINGBUFFER_ENABLE_SANITIZERS "Build with -fsanitize=address,undefined" OFF)
  if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
    set(CMAKE_BUILD_TYPE Debug CACHE STRING "Build type" FORCE)
  endif()
  set(CMAKE_CXX_EXTENSIONS OFF)
  if(RINGBUFFER_ENABLE_SANITIZERS)
    add_compile_options(-fsanitize=address,undefined -fno-omit-frame-pointer)
    add_link_options(-fsanitize=address,undefined)
  endif()
endif()

list(APPEND CMAKE_MODULE_PATH "${PROJECT_SOURCE_DIR}/cmake")
include(RingbufferWarnings)

# --- ringbuffer::ringbuffer — header-only ------------------------------
add_library(ringbuffer INTERFACE)
add_library(ringbuffer::ringbuffer ALIAS ringbuffer)
target_include_directories(ringbuffer INTERFACE ${PROJECT_SOURCE_DIR}/include)
target_compile_features(ringbuffer INTERFACE cxx_std_17)

if(RINGBUFFER_BUILD_EXAMPLES)
  add_subdirectory(examples)
endif()

if(RINGBUFFER_BUILD_TESTS)
  enable_testing()
  include(RingbufferDependencies)
  add_subdirectory(tests)
endif()
