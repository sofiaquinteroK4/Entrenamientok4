# A separate project that uses the *installed* ringbuffer, the way any
# other project would. It knows nothing about the ringbuffer sources: it
# only gets CMAKE_PREFIX_PATH pointing at the install folder (see
# cmake/RunConsumerTest.cmake, which builds and runs it as a CTest test).

cmake_minimum_required(VERSION 3.18...3.28)
project(ringbuffer_consumer LANGUAGES CXX)

# C++14 on purpose: the code needs C++17 (RingBuffer uses if constexpr),
# so this only builds if the installed package carries its cxx_std_17
# requirement. CMake then uses the higher of the two.
set(CMAKE_CXX_STANDARD 14)

# The version is a variable so the test can also ask for 2.0 and check
# that it's refused (the package only promises 1.x compatibility).
if(NOT DEFINED RINGBUFFER_REQUIRED_VERSION)
  set(RINGBUFFER_REQUIRED_VERSION 1.0)
endif()
find_package(ringbuffer ${RINGBUFFER_REQUIRED_VERSION} REQUIRED CONFIG)

add_executable(ringbuffer_consumer main.cpp)
target_link_libraries(ringbuffer_consumer PRIVATE ringbuffer::ringbuffer)
