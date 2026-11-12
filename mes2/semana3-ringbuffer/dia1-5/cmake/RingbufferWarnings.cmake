# ringbuffer_enable_warnings(<target>)
#
# Turns on the repo's warning flags for one target, PRIVATE: they apply
# when compiling that target's own sources, and don't spread to whoever
# links to it, or to third-party code like GoogleTest. Compare with
# Month 1's root CMakeLists.txt, where add_compile_options() applies the
# flags to every target in every subdirectory.
function(ringbuffer_enable_warnings target)
  if(MSVC)
    target_compile_options(${target} PRIVATE /W4)
    if(RINGBUFFER_WARNINGS_AS_ERRORS)
      target_compile_options(${target} PRIVATE /WX)
    endif()
  else()
    target_compile_options(${target} PRIVATE
      -Wall -Wextra -Wpedantic -Wshadow -Wconversion)
    if(RINGBUFFER_WARNINGS_AS_ERRORS)
      target_compile_options(${target} PRIVATE -Werror)
    endif()
  endif()
endfunction()
