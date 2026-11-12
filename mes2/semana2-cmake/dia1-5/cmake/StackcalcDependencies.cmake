# External dependencies: only GoogleTest, and only for the tests.
#
# Two ways to get it, chosen with STACKCALC_USE_SYSTEM_GTEST:
#
# - OFF (default) — FetchContent: CMake downloads a pinned release at
#   configure time and builds it as part of this project. Nothing to
#   install, and every machine uses exactly the same version. Needs
#   network on the first configure of a build directory.
#
# - ON — find_package: uses a GoogleTest already installed on the
#   system (apt install libgtest-dev, brew install googletest, vcpkg...).
#   No download, but the version depends on the machine.
#
# Both end up providing the same imported target, GTest::gtest_main, so
# tests/CMakeLists.txt doesn't care which one was used.

if(STACKCALC_USE_SYSTEM_GTEST)
  find_package(GTest REQUIRED)
  message(STATUS "stackcalc: using installed GoogleTest ${GTest_VERSION}")
else()
  include(FetchContent)

  # Pinned by version AND by hash: if the file ever changed (or the
  # download were tampered with), the configure step fails instead of
  # silently building something else. A Git tag alone can be moved.
  FetchContent_Declare(googletest
    URL https://github.com/google/googletest/archive/refs/tags/v1.17.0.tar.gz
    URL_HASH SHA256=65fab701d9829d38cb77c14acdc431d2108bfdbf8979e40eb8ae567edf10b27c)

  # GoogleTest's own options, set before it's added: don't install it
  # along with our project, and skip GoogleMock, which we don't use.
  set(INSTALL_GTEST OFF CACHE BOOL "" FORCE)
  set(BUILD_GMOCK OFF CACHE BOOL "" FORCE)
  # On Windows/MSVC, use the same C runtime as our targets.
  set(gtest_force_shared_crt ON CACHE BOOL "" FORCE)

  FetchContent_MakeAvailable(googletest)
  message(STATUS "stackcalc: using GoogleTest 1.17.0 from FetchContent")
endif()
