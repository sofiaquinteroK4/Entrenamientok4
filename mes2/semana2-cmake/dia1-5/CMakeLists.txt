# =====================================================================
# stackcalc — Month 2, Week 2: a real CMake project.
# =====================================================================
#
# A standalone project: it builds on its own from this folder
#
#   mkdir build && cd build && cmake .. && cmake --build . && ctest
#
# and also as part of the whole repo (the root CMakeLists.txt does
# add_subdirectory() on it). See README.md for the layout and why each
# piece is here.

# 3.18 is the oldest version with everything used here
# (FetchContent_MakeAvailable, gtest_discover_tests DISCOVERY_MODE).
# The "...3.28" range means "behave like 3.28 when available", so newer
# CMake versions don't print policy warnings.
cmake_minimum_required(VERSION 3.18...3.28)

project(stackcalc
  VERSION 0.1.0
  DESCRIPTION "Stack<T> and an RPN calculator built on it"
  LANGUAGES CXX)

# Is this the top-level project, or included by the repo's root? A few
# settings (build type, sanitizers) belong to whoever runs the build,
# so a subproject shouldn't impose them on its parent.
if(CMAKE_SOURCE_DIR STREQUAL PROJECT_SOURCE_DIR)
  set(STACKCALC_IS_TOP_LEVEL ON)
else()
  set(STACKCALC_IS_TOP_LEVEL OFF)
endif()

# --- Options (change with -D<NAME>=ON/OFF) ---------------------------
option(STACKCALC_BUILD_EXAMPLES "Build the demos in examples/" ON)
option(STACKCALC_BUILD_TESTS "Build the GoogleTest tests in tests/" ON)
option(STACKCALC_USE_SYSTEM_GTEST
  "Use an installed GoogleTest (find_package) instead of downloading it (FetchContent)" OFF)
option(STACKCALC_WARNINGS_AS_ERRORS "Treat compiler warnings as errors" OFF)

if(STACKCALC_IS_TOP_LEVEL)
  option(STACKCALC_ENABLE_SANITIZERS "Build with -fsanitize=address,undefined" OFF)

  # Single-config generators (Makefiles, Ninja) build with no
  # optimization and no debug info if no type is given; default to Debug.
  if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
    set(CMAKE_BUILD_TYPE Debug CACHE STRING "Build type" FORCE)
  endif()

  set(CMAKE_CXX_EXTENSIONS OFF) # -std=c++17, not -std=gnu++17

  # Sanitizers must cover every object linked into a test, GoogleTest
  # included, so these are directory-wide on purpose (unlike warnings).
  if(STACKCALC_ENABLE_SANITIZERS)
    add_compile_options(-fsanitize=address,undefined -fno-omit-frame-pointer)
    add_link_options(-fsanitize=address,undefined)
  endif()
endif()

# Lets CMake find the helper modules in cmake/.
list(APPEND CMAKE_MODULE_PATH "${PROJECT_SOURCE_DIR}/cmake")
include(StackcalcWarnings)

# --- Targets ---------------------------------------------------------
add_subdirectory(src) # the libraries: stackcalc::stack, stackcalc::rpn

if(STACKCALC_BUILD_EXAMPLES)
  add_subdirectory(examples)
endif()

if(STACKCALC_BUILD_TESTS)
  # enable_testing() must be called in the top-level directory for
  # `ctest` to find the tests there; harmless if the root already did.
  enable_testing()
  include(StackcalcDependencies) # GoogleTest: FetchContent or find_package
  add_subdirectory(tests)
endif()
