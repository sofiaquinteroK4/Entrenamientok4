add_library(templates_stack_lib INTERFACE)
target_include_directories(templates_stack_lib INTERFACE include)

# One demo per theory day (Days 1-3) plus the Stack<T> demo (Days 4-5).
foreach(demo dia1_function_templates dia2_class_templates dia3_constexpr_auto stack)
  add_executable(demo_${demo} examples/demo_${demo}.cpp)
  target_link_libraries(demo_${demo} PRIVATE templates_stack_lib)
endforeach()

add_subdirectory(tests)
