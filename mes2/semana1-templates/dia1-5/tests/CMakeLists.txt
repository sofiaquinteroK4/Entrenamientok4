# One executable per test file, one add_test() per executable (same
# pattern as Month 1, Weeks 3-4). Every test gets the "mes2-semana1"
# label, so this week can be run on its own with `ctest -L mes2-semana1`.
foreach(name basico tipos copia_movimiento deduccion)
  add_executable(test_stack_${name} test_${name}.cpp)
  target_link_libraries(test_stack_${name} PRIVATE templates_stack_lib)
  add_test(NAME stack_${name} COMMAND test_stack_${name})
  set_tests_properties(stack_${name} PROPERTIES LABELS mes2-semana1)
endforeach()
