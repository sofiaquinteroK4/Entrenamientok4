# Month 3, Week 2: a thread-safe queue.
# Same layout as Week 1: a header-only library in include/, one demo per
# day in examples/, tests in tests/ (label mes3-semana2).

# std::thread needs the platform's thread library (-pthread on Linux).
find_package(Threads REQUIRED)

add_library(tsqueue_lib INTERFACE)
target_include_directories(tsqueue_lib INTERFACE include)
target_link_libraries(tsqueue_lib INTERFACE Threads::Threads)

# Day 1: theory demo (std::atomic). Day 4: stress run with poison pills.
# Day 5: shutdown with close().
foreach(demo dia1_atomic dia4_stress dia5_shutdown)
  add_executable(demo_${demo} examples/demo_${demo}.cpp)
  target_link_libraries(demo_${demo} PRIVATE tsqueue_lib)
endforeach()

add_subdirectory(tests)
