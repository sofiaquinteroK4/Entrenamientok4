# GoogleTest, for the tests only. Same two options as Week 2 (see
# mes2/semana2-cmake/dia1-5/cmake/StackcalcDependencies.cmake), plus one
# more case: if GTest::gtest_main already exists, reuse it.
#
# That happens when the whole repo is built from the root: Week 2 has
# already fetched GoogleTest, and fetching or finding it again would
# either do nothing (same FetchContent name) or mix two versions.

if(TARGET GTest::gtest_main)
  message(STATUS "ringbuffer: reusing the GoogleTest already in this build")
elseif(RINGBUFFER_USE_SYSTEM_GTEST)
  find_package(GTest REQUIRED)
  message(STATUS "ringbuffer: using installed GoogleTest ${GTest_VERSION}")
else()
  include(FetchContent)
  FetchContent_Declare(googletest
    URL https://github.com/google/googletest/archive/refs/tags/v1.17.0.tar.gz
    URL_HASH SHA256=65fab701d9829d38cb77c14acdc431d2108bfdbf8979e40eb8ae567edf10b27c)
  set(INSTALL_GTEST OFF CACHE BOOL "" FORCE)
  set(BUILD_GMOCK OFF CACHE BOOL "" FORCE)
  set(gtest_force_shared_crt ON CACHE BOOL "" FORCE)
  FetchContent_MakeAvailable(googletest)
  message(STATUS "ringbuffer: using GoogleTest 1.17.0 from FetchContent")
endif()
