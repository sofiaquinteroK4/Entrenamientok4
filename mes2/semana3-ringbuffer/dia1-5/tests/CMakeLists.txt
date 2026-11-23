# Day 4: the tests, registered in CTest.
#
# One GoogleTest executable per area. gtest_discover_tests() calls
# add_test() once for each TEST in it (the same command Month 1 wrote by
# hand), so every case is its own CTest test, with the label
# mes2-semana3:
#
#   ctest -L mes2-semana3            this week only
#   ctest -R Overflow                one area
#   ctest -N                         list them without running

include(GoogleTest)

# Week 3 wrote basico, wraparound, overflow and tipos (label
# mes2-semana3); Week 4 added underflow and typed (label mes2-semana4)
# and more cases to overflow.
set(week3_areas basico wraparound overflow tipos)
set(week4_areas underflow typed)

foreach(area ${week3_areas} ${week4_areas})
  if(area IN_LIST week4_areas)
    set(week_label mes2-semana4)
  else()
    set(week_label mes2-semana3)
  endif()

  add_executable(ringbuffer_test_${area} test_${area}.cpp)
  target_link_libraries(ringbuffer_test_${area} PRIVATE
    ringbuffer::ringbuffer
    GTest::gtest_main)
  ringbuffer_enable_warnings(ringbuffer_test_${area})
  # Day 5 adjustment: bounds checks inside the standard library, for the
  # tests only. std::array::operator[] doesn't check its index, and ASan
  # can't see an overflow that stays inside the same object (slots_ is
  # followed by head_ and size_). With these, an index past N stops the
  # test right there. Each macro is ignored by the other library:
  # - libstdc++ (GCC/Linux): an assertion with a message.
  # - libc++ (Clang/macOS): a trap (SIGTRAP), no message.
  target_compile_definitions(ringbuffer_test_${area} PRIVATE
    _GLIBCXX_ASSERTIONS
    _LIBCPP_HARDENING_MODE=_LIBCPP_HARDENING_MODE_EXTENSIVE)
  gtest_discover_tests(ringbuffer_test_${area}
    TEST_PREFIX "ringbuffer.${area}."
    DISCOVERY_MODE PRE_TEST
    NO_PRETTY_TYPES   # typed tests: our names ("string_reject"), not the full type
    PROPERTIES LABELS ${week_label})
endforeach()

# --- Week 4, Day 3: checks on the library's packaging --------------------

# The header compiles on its own, and every member compiles (an object
# library: compiled, never linked or run).
add_library(ringbuffer_header_alone OBJECT header_alone.cpp)
target_link_libraries(ringbuffer_header_alone PRIVATE ringbuffer::ringbuffer)
ringbuffer_enable_warnings(ringbuffer_header_alone)

# Install + find_package() from a separate project, as a CTest test.
if(RINGBUFFER_INSTALL)
  add_test(NAME ringbuffer.install.FindPackageConsumer
    COMMAND ${CMAKE_COMMAND}
      -DRB_BUILD_DIR=${PROJECT_BINARY_DIR}
      -DRB_CONSUMER_DIR=${CMAKE_CURRENT_SOURCE_DIR}/consumer
      -DRB_WORK_DIR=${CMAKE_CURRENT_BINARY_DIR}/consumer-test
      -DRB_GENERATOR=${CMAKE_GENERATOR}
      -DRB_CXX_COMPILER=${CMAKE_CXX_COMPILER}
      -DRB_OSX_SYSROOT=${CMAKE_OSX_SYSROOT}
      -P ${PROJECT_SOURCE_DIR}/cmake/RunConsumerTest.cmake)
  set_tests_properties(ringbuffer.install.FindPackageConsumer PROPERTIES
    LABELS mes2-semana4)
endif()
