# The demos are executables that only link to the libraries: they get
# the include directory and C++17 through target_link_libraries(),
# without repeating any of it here.

add_executable(stackcalc_demo_stack demo_stack.cpp)
target_link_libraries(stackcalc_demo_stack PRIVATE stackcalc::stack)
stackcalc_enable_warnings(stackcalc_demo_stack)

add_executable(stackcalc_demo_rpn demo_rpn.cpp)
target_link_libraries(stackcalc_demo_rpn PRIVATE stackcalc::rpn)
stackcalc_enable_warnings(stackcalc_demo_rpn)
