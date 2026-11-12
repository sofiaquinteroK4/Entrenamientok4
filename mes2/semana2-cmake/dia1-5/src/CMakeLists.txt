# The project's two libraries. Every target also gets a namespaced
# ALIAS (stackcalc::stack): other targets link to the alias, so a typo
# is a configure error ("target not found") instead of being taken as
# the name of a system library to pass to the linker.

# --- stackcalc::stack — header-only ------------------------------------
# Stack<T> is a template, so it has no .cpp and there's nothing to
# compile: an INTERFACE library only carries "usage requirements" (the
# include directory and C++17) to whoever links to it.
add_library(stackcalc_stack INTERFACE)
add_library(stackcalc::stack ALIAS stackcalc_stack)
target_include_directories(stackcalc_stack INTERFACE ${PROJECT_SOURCE_DIR}/include)
target_compile_features(stackcalc_stack INTERFACE cxx_std_17)

# --- stackcalc::rpn — compiled -----------------------------------------
# No STATIC/SHARED keyword: it's a static library by default, and a
# shared one with -DBUILD_SHARED_LIBS=ON, without touching this file.
add_library(stackcalc_rpn rpn.cpp)
add_library(stackcalc::rpn ALIAS stackcalc_rpn)

# PUBLIC: needed to compile rpn.cpp AND by anyone who includes
# stackcalc/rpn.hpp, so it propagates to the targets that link to it.
target_include_directories(stackcalc_rpn PUBLIC ${PROJECT_SOURCE_DIR}/include)
target_compile_features(stackcalc_rpn PUBLIC cxx_std_17)

# PRIVATE: rpn.cpp uses Stack<double>, but rpn.hpp doesn't mention it,
# so users of stackcalc::rpn don't inherit this link.
target_link_libraries(stackcalc_rpn PRIVATE stackcalc::stack)

stackcalc_enable_warnings(stackcalc_rpn)
