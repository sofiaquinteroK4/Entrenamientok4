# One executable per test file, one add_test() per executable (same
# pattern as Week 1). Label mes3-semana2:
#   ctest --test-dir build -L mes3-semana2
foreach(name basico cierre concurrencia)
  add_executable(test_tsqueue_${name} test_${name}.cpp)
  target_link_libraries(test_tsqueue_${name} PRIVATE tsqueue_lib)
  add_test(NAME tsqueue_${name} COMMAND test_tsqueue_${name})
  # A deadlock (e.g. close() failing to wake a consumer) makes a test
  # hang instead of fail: the timeout turns it into a failure.
  set_tests_properties(tsqueue_${name} PROPERTIES LABELS mes3-semana2 TIMEOUT 60)
endforeach()

# The Day 4 and Day 5 demos validate their own run (exit code 1 if
# anything is lost, duplicated or out of order), so they double as tests.
add_test(NAME tsqueue_demo_stress COMMAND demo_dia4_stress 4 4 5000)
add_test(NAME tsqueue_demo_shutdown COMMAND demo_dia5_shutdown 4 4 5000)
set_tests_properties(tsqueue_demo_stress tsqueue_demo_shutdown
  PROPERTIES LABELS mes3-semana2 TIMEOUT 60)
