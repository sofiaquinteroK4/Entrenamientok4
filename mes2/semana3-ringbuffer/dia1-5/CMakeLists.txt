# =====================================================================
# ringbuffer — Month 2, Weeks 3-4: RingBuffer<T, N, Policy>.
# =====================================================================
#
# A header-only library, with its tests and demo as separate, optional
# consumers. Three ways to use it, all checked by the tests:
#
#   1. On its own (development):
#        mkdir build && cd build && cmake .. && cmake --build . && ctest
#   2. Inside another CMake project (add_subdirectory / FetchContent):
#        add_subdirectory(ringbuffer)  ->  link to ringbuffer::ringbuffer
#      Tests and demo are off by default then: the parent doesn't pay for
#      GoogleTest it didn't ask for.
#   3. Installed (cmake --install), then from any other project:
#        find_package(ringbuffer 1.0 REQUIRED)  ->  ringbuffer::ringbuffer
#
# Same skeleton as Week 2 (mes2/semana2-cmake/dia1-5), minus src/:
# RingBuffer is a template, so there's nothing to compile.

cmake_minimum_required(VERSION 3.18...3.28)

project(ringbuffer
  VERSION 1.0.0
  DESCRIPTION "Fixed-capacity ring buffer with a compile-time overflow policy"
  LANGUAGES CXX)

if(CMAKE_SOURCE_DIR STREQUAL PROJECT_SOURCE_DIR)
  set(RINGBUFFER_IS_TOP_LEVEL ON)
else()
  set(RINGBUFFER_IS_TOP_LEVEL OFF)
endif()

# --- Options -----------------------------------------------------------
# Tests, demo and install rules default to ON only when this is the main
# project. A parent can still turn them on with a cache default,
# set(RINGBUFFER_BUILD_TESTS ON CACHE BOOL "") before add_subdirectory()
# (the repo's root CMakeLists.txt does), so a -D on the command line wins.
option(RINGBUFFER_BUILD_TESTS "Build the GoogleTest tests in tests/" ${RINGBUFFER_IS_TOP_LEVEL})
option(RINGBUFFER_BUILD_EXAMPLES "Build the demo in examples/" ${RINGBUFFER_IS_TOP_LEVEL})
option(RINGBUFFER_INSTALL "Generate install rules and the find_package() config" ${RINGBUFFER_IS_TOP_LEVEL})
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
include(GNUInstallDirs) # CMAKE_INSTALL_INCLUDEDIR, CMAKE_INSTALL_DATADIR...
include(RingbufferWarnings)

# --- The library: ringbuffer::ringbuffer (header-only) -------------------
# It carries no warning flags or definitions of ours: those belong to the
# tests and the demo, not to every project that uses the library.
add_library(ringbuffer INTERFACE)
add_library(ringbuffer::ringbuffer ALIAS ringbuffer)

# Two include paths for the same headers: the source folder while
# building this project, the install folder once installed. The
# generator expressions pick one; without them, the installed package
# would point at this checkout's absolute path.
target_include_directories(ringbuffer INTERFACE
  $<BUILD_INTERFACE:${PROJECT_SOURCE_DIR}/include>
  $<INSTALL_INTERFACE:${CMAKE_INSTALL_INCLUDEDIR}>)
target_compile_features(ringbuffer INTERFACE cxx_std_17)

if(RINGBUFFER_INSTALL)
  include(RingbufferInstall)
endif()

# --- Consumers: demo and tests -------------------------------------------
if(RINGBUFFER_BUILD_EXAMPLES)
  add_subdirectory(examples)
endif()

if(RINGBUFFER_BUILD_TESTS)
  enable_testing()
  include(RingbufferDependencies)
  add_subdirectory(tests)
endif()
