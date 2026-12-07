# One executable per test file, one add_test() per executable (same
# pattern as Weeks 1-2). Label mes3-semana3:
#   ctest --test-dir build -L mes3-semana3
foreach(name submit concurrencia shutdown)
  add_executable(test_pool_${name} test_${name}.cpp)
  target_link_libraries(test_pool_${name} PRIVATE threadpool_lib)
  add_test(NAME pool_${name} COMMAND test_pool_${name})
  # A shutdown that never wakes or joins a worker hangs instead of
  # failing: the timeout turns it into a failure.
  set_tests_properties(pool_${name} PROPERTIES LABELS mes3-semana3 TIMEOUT 60)
endforeach()

# The Day 2, 4 and 5 demos validate their own run (exit code 1 on a
# wrong result), so they double as tests.
add_test(NAME pool_demo_workers COMMAND pool_demo_dia2_workers 3 9)
add_test(NAME pool_demo_sums COMMAND pool_demo_dia4_sums 4 1000000 16)
add_test(NAME pool_demo_shutdown COMMAND pool_demo_dia5_shutdown)
set_tests_properties(pool_demo_workers pool_demo_sums pool_demo_shutdown
  PROPERTIES LABELS mes3-semana3 TIMEOUT 60)
