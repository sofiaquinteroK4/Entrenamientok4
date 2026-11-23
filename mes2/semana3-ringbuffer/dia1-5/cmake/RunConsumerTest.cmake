# Runs as a CTest test (cmake -P): installs ringbuffer into a scratch
# folder, then configures, builds and runs tests/consumer/ against it.
#
# Inputs (-D...): RB_BUILD_DIR, RB_CONSUMER_DIR, RB_WORK_DIR,
# RB_GENERATOR, RB_CXX_COMPILER, RB_OSX_SYSROOT (may be empty).
#
# Any failing step stops with FATAL_ERROR, which makes `cmake -P` exit
# with an error, which is what CTest reports as a failed test.

file(REMOVE_RECURSE "${RB_WORK_DIR}")

set(consumer_args
  -G "${RB_GENERATOR}"
  "-DCMAKE_PREFIX_PATH=${RB_WORK_DIR}/prefix"
  "-DCMAKE_CXX_COMPILER=${RB_CXX_COMPILER}")
if(RB_OSX_SYSROOT)
  list(APPEND consumer_args "-DCMAKE_OSX_SYSROOT=${RB_OSX_SYSROOT}")
endif()

function(run_step name)
  execute_process(COMMAND ${ARGN}
                  RESULT_VARIABLE result
                  OUTPUT_VARIABLE output
                  ERROR_VARIABLE output)
  if(NOT result EQUAL 0)
    message(FATAL_ERROR "${name} failed (${result}):\n${output}")
  endif()
  message(STATUS "${name}: OK")
endfunction()

# 1. Install, exactly like a user would.
run_step("install" "${CMAKE_COMMAND}" --install "${RB_BUILD_DIR}" --prefix "${RB_WORK_DIR}/prefix")
foreach(expected
    include/ringbuffer/RingBuffer.hpp
    share/ringbuffer/cmake/ringbufferConfig.cmake
    share/ringbuffer/cmake/ringbufferConfigVersion.cmake
    share/ringbuffer/cmake/ringbufferTargets.cmake)
  if(NOT EXISTS "${RB_WORK_DIR}/prefix/${expected}")
    message(FATAL_ERROR "install did not create ${expected}")
  endif()
endforeach()

# 2. A separate project finds it with find_package(ringbuffer 1.0),
#    builds, and runs.
run_step("configure consumer"
  "${CMAKE_COMMAND}" -S "${RB_CONSUMER_DIR}" -B "${RB_WORK_DIR}/build" ${consumer_args})
run_step("build consumer" "${CMAKE_COMMAND}" --build "${RB_WORK_DIR}/build")
run_step("run consumer" "${RB_WORK_DIR}/build/ringbuffer_consumer")

# 3. Asking for an incompatible version (2.0) must fail.
execute_process(
  COMMAND "${CMAKE_COMMAND}" -S "${RB_CONSUMER_DIR}" -B "${RB_WORK_DIR}/build-v2"
          ${consumer_args} -DRINGBUFFER_REQUIRED_VERSION=2.0
  RESULT_VARIABLE result OUTPUT_QUIET ERROR_QUIET)
if(result EQUAL 0)
  message(FATAL_ERROR "find_package(ringbuffer 2.0) succeeded, but 1.x shouldn't satisfy it")
endif()
message(STATUS "find_package(ringbuffer 2.0) refused: OK")
