# Month 3, Week 1: concurrency fundamentals.
# Same layout as Month 2, Week 1: a header-only library in include/,
# one demo per day in examples/, tests in tests/ (label mes3-semana1).

# std::thread needs the platform's thread library (-pthread on Linux).
# Threads::Threads adds the right flag everywhere, including macOS where
# it happens to be built in.
find_package(Threads REQUIRED)

add_library(concurrency_lib INTERFACE)
target_include_directories(concurrency_lib INTERFACE include)
target_link_libraries(concurrency_lib INTERFACE Threads::Threads)

# Days 1-3: theory demos. Days 4-5: producer-consumer.
foreach(demo dia1_thread dia2_mutex dia3_condition_variable
             productor_consumidor multi_productor_consumidor)
  add_executable(demo_${demo} examples/demo_${demo}.cpp)
  target_link_libraries(demo_${demo} PRIVATE concurrency_lib)
endforeach()

add_subdirectory(tests)
