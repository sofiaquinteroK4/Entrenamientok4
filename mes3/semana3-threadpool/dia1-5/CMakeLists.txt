# Month 3, Week 3: a thread pool skeleton.
# Same layout as Weeks 1-2: a header-only library in include/, one demo
# per day in examples/, tests in tests/ (label mes3-semana3).

# The pool reuses Week 2's ThreadSafeQueue through its CMake target
# (tsqueue_lib, defined in mes3/semana2-threadsafe-queue/dia1-5) instead
# of copying the header: a fix to the queue reaches the pool too.
# tsqueue_lib already brings the include path and Threads::Threads.
add_library(threadpool_lib INTERFACE)
target_include_directories(threadpool_lib INTERFACE include)
target_link_libraries(threadpool_lib INTERFACE tsqueue_lib)

# Day 2: workers' life cycle. Day 3: futures. Day 4: sums.
# Day 5: shutdown. Executables are prefixed pool_: target names are
# global in CMake, and Week 2 already has a demo_dia5_shutdown.
foreach(demo dia2_workers dia3_futures dia4_sums dia5_shutdown)
  add_executable(pool_demo_${demo} examples/demo_${demo}.cpp)
  target_link_libraries(pool_demo_${demo} PRIVATE threadpool_lib)
endforeach()

add_subdirectory(tests)
