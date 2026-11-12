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

foreach(area basico wraparound overflow tipos)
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
    PROPERTIES LABELS mes2-semana3)
endforeach()
