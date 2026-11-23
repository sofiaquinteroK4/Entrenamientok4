# One executable per test file, one add_test() per executable (same
# pattern as Month 2, Week 1). Label mes3-semana1:
#   ctest --test-dir build -L mes3-semana1
foreach(name basico bloqueo concurrencia)
  add_executable(test_queue_${name} test_${name}.cpp)
  target_link_libraries(test_queue_${name} PRIVATE concurrency_lib)
  add_test(NAME queue_${name} COMMAND test_queue_${name})
  # A deadlock makes a test hang instead of fail: the timeout turns it
  # into a failure.
  set_tests_properties(queue_${name} PROPERTIES LABELS mes3-semana1 TIMEOUT 60)
endforeach()

# Day 5's demo validates its own run (exit code 1 if anything is lost,
# duplicated or out of order), so it doubles as a test.
add_test(NAME queue_demo_multi COMMAND demo_multi_productor_consumidor 4 4 5000 2)
set_tests_properties(queue_demo_multi PROPERTIES LABELS mes3-semana1 TIMEOUT 60)
