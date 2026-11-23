cmake_minimum_required(VERSION 3.16)
project(entrenamiento CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

if(NOT CMAKE_BUILD_TYPE)
  set(CMAKE_BUILD_TYPE Debug)
endif()

add_compile_options(-Wall -Wextra -Wpedantic -Wshadow -Wconversion)

option(ENABLE_SANITIZERS "Build with -fsanitize=address,undefined" OFF)
if(ENABLE_SANITIZERS)
  add_compile_options(-fsanitize=address,undefined -fno-omit-frame-pointer)
  add_link_options(-fsanitize=address,undefined)
endif()

# Month 3: ThreadSanitizer finds data races and lock-order inversions
# (possible deadlocks) at run time. It can't be combined with ASan, so
# it's a separate option and a separate build directory.
option(ENABLE_TSAN "Build with -fsanitize=thread" OFF)
if(ENABLE_TSAN AND ENABLE_SANITIZERS)
  message(FATAL_ERROR "ENABLE_TSAN and ENABLE_SANITIZERS can't be used together")
endif()
if(ENABLE_TSAN)
  add_compile_options(-fsanitize=thread -fno-omit-frame-pointer)
  add_link_options(-fsanitize=thread)
endif()

enable_testing()

add_subdirectory(semana1-raii-smartpointers/dia1-3)
add_subdirectory(semana1-raii-smartpointers/dia4-5)
add_subdirectory(semana2-regla-de-cinco/dia1-5)
add_subdirectory(semana3-stl-testing/dia1-5)
add_subdirectory(semana4-imagebuffer/dia1-5)

add_subdirectory(mes2/semana1-templates/dia1-5)
add_subdirectory(mes2/semana2-cmake/dia1-5)
# Month 2, Weeks 3-4: as a subproject, ringbuffer leaves its tests, demo
# and install rules off by default (a project that only uses the library
# doesn't want them). This repo does want them, so it asks.
set(RINGBUFFER_BUILD_TESTS ON)
set(RINGBUFFER_BUILD_EXAMPLES ON)
set(RINGBUFFER_INSTALL ON)
add_subdirectory(mes2/semana3-ringbuffer/dia1-5)

add_subdirectory(mes3/semana1-concurrencia/dia1-5)
