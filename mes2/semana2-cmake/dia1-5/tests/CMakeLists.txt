# GoogleTest tests. Unlike Month 1 (one executable and one add_test()
# per file), there is a single executable, and gtest_discover_tests()
# asks it for the list of its TESTs and registers each one as its own
# CTest test, so `ctest` shows (and can filter) every case by name.

include(GoogleTest)

add_executable(stackcalc_tests test_stack.cpp test_rpn.cpp)
target_link_libraries(stackcalc_tests PRIVATE
  stackcalc::stack
  stackcalc::rpn
  GTest::gtest_main) # gtest + a main() that runs every TEST
stackcalc_enable_warnings(stackcalc_tests)

gtest_discover_tests(stackcalc_tests
  TEST_PREFIX "stackcalc."    # unique names when built from the repo root
  DISCOVERY_MODE PRE_TEST     # list the tests when ctest runs, not at build time
  NO_PRETTY_TYPES             # typed tests: our names ("string"), not
                              # "std::basic_string<char, ...>"
  PROPERTIES LABELS mes2-semana2)
