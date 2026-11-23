# Install rules and the files find_package(ringbuffer) reads.
#
#   cmake --install build --prefix <dir>
#
# installs:
#   <dir>/include/ringbuffer/RingBuffer.hpp
#   <dir>/share/ringbuffer/cmake/ringbufferTargets.cmake        the target, ringbuffer::ringbuffer
#   <dir>/share/ringbuffer/cmake/ringbufferConfig.cmake         what find_package() loads
#   <dir>/share/ringbuffer/cmake/ringbufferConfigVersion.cmake  version check
#
# share/ and not lib/: the package is header-only, so the same files work
# on every architecture (hence ARCH_INDEPENDENT below, too).

include(CMakePackageConfigHelpers)

set(RINGBUFFER_CMAKE_DIR "${CMAKE_INSTALL_DATADIR}/ringbuffer/cmake")

# The headers: the whole include/ folder, keeping the ringbuffer/ level.
install(DIRECTORY "${PROJECT_SOURCE_DIR}/include/"
        DESTINATION "${CMAKE_INSTALL_INCLUDEDIR}")

# The target and its usage requirements (include dir, C++17), written to
# ringbufferTargets.cmake with the ringbuffer:: namespace: the installed
# name is the same ringbuffer::ringbuffer as the in-tree ALIAS, so code
# that links to it doesn't change between add_subdirectory and
# find_package.
install(TARGETS ringbuffer EXPORT ringbufferTargets)
install(EXPORT ringbufferTargets
        NAMESPACE ringbuffer::
        DESTINATION "${RINGBUFFER_CMAKE_DIR}")

configure_package_config_file(
  "${PROJECT_SOURCE_DIR}/cmake/ringbufferConfig.cmake.in"
  "${PROJECT_BINARY_DIR}/ringbufferConfig.cmake"
  INSTALL_DESTINATION "${RINGBUFFER_CMAKE_DIR}")

# find_package(ringbuffer 1.0) accepts any 1.x: SameMajorVersion means a
# change in the major version (2.0) is a breaking change.
write_basic_package_version_file(
  "${PROJECT_BINARY_DIR}/ringbufferConfigVersion.cmake"
  VERSION ${PROJECT_VERSION}
  COMPATIBILITY SameMajorVersion
  ARCH_INDEPENDENT)

install(FILES
          "${PROJECT_BINARY_DIR}/ringbufferConfig.cmake"
          "${PROJECT_BINARY_DIR}/ringbufferConfigVersion.cmake"
        DESTINATION "${RINGBUFFER_CMAKE_DIR}")
