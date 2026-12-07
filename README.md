# C++ Training

Exercises from the training plan, organized by week. Month 1 is at the
root (`semana1-...` to `semana4-...`), Month 2 is under `mes2/`, Month 3 under `mes3/`. Starting from Month 1,
CMake + CTest is the only build and test stack: each week exposes a
header-only library in `include/`, a demo executable in `examples/` (with
the teaching prints), and real assertion-based tests in `tests/`, with no
external frameworks until Month 2, Week 2, which introduces GoogleTest
through `FetchContent`. Because of that, the first `cmake -S . -B build`
of a new build directory downloads GoogleTest 1.17.0 (needs network).
Two projects use it, each with its own prefix, so both have to be told.
To skip it, turn off both test suites:

```bash
cmake -S . -B build -DSTACKCALC_BUILD_TESTS=OFF -DRINGBUFFER_BUILD_TESTS=OFF
```

or use an installed GoogleTest with `-DSTACKCALC_USE_SYSTEM_GTEST=ON
-DRINGBUFFER_USE_SYSTEM_GTEST=ON` (see the [Month 2 Week 2
README](mes2/semana2-cmake/dia1-5/README.md) and the [Weeks 3-4
README](mes2/semana3-ringbuffer/dia1-5/README.md)).

## Folder -> plan map

| Folder | Week / Days | Topic | Status |
| --- | --- | --- | --- |
| `semana1-raii-smartpointers/dia1-3/` | Week 1, Days 1-3 | Ownership (`LifetimeTracker`), `unique_ptr` (transfer + deleters), `shared_ptr`/`weak_ptr` (reference counting + circular reference) | Done |
| `semana1-raii-smartpointers/dia4-5/` | Week 1, Days 4-5 | RAII over a raw buffer (`RaiiBuffer`, move-only) | Done |
| `semana2-regla-de-cinco/dia1-5/` | Week 2, Days 1-5 | const-correctness + Rule of 3/5/0 + deep copy + move (`Buffer`) | Done |
| `semana3-stl-testing/dia1-5/` | Week 3 | Idiomatic STL (`<algorithm>` instead of manual loops) + unit testing fundamentals + CTest (`Buffer` with iterators) | Done |
| `semana4-imagebuffer/dia1-5/` | Week 4 | Consolidation: `ImageBuffer` (RAII + Rule of 5 + STL), edge-case CTest suite, sanitizers and leak checks | Done |
| `mes2/semana1-templates/dia1-5/` | Month 2, Week 1 | Template fundamentals: function/class templates, deduction, `constexpr`/`auto`; `Stack<T>` tested with several types | Done |
| `mes2/semana2-cmake/dia1-5/` | Month 2, Week 2 | A standalone CMake project (`stackcalc`): `include/`/`src/`/`tests/`/`examples/`, library targets, GoogleTest via `FetchContent`/`find_package`; `Stack<T>` + an RPN calculator | Done |
| `mes2/semana3-ringbuffer/dia1-5/` | Month 2, Weeks 3-4 | `RingBuffer<T, N, Policy>`: fixed capacity, wraparound, compile-time overflow policy (reject / overwrite oldest). Week 4 (Month 2 consolidation): overflow/underflow and typed tests, hand-written copy/move after the tests found 3 bugs, install + `find_package`; 140 CTest tests. Its README closes Month 2 | Done |
| `mes3/semana1-concurrencia/dia1-5/` | Month 3, Week 1 | Concurrency fundamentals: `std::thread`, `std::mutex` (`lock_guard`/`unique_lock`, deadlocks), `std::condition_variable` (spurious wakeups); `BlockingQueue<T>` for producer-consumer, 1→1 then N→M with validation; checked under ThreadSanitizer | Done |
| `mes3/semana2-threadsafe-queue/dia1-5/` | Month 3, Week 2 | Thread-safe queue: `std::atomic` (when a mutex isn't needed), then `ThreadSafeQueue<T>` (unbounded, blocking `pop`, `try_pop`, clean shutdown) | Done |
| `mes3/semana3-threadpool/dia1-5/` | Month 3, Week 3 | Thread pool skeleton: N workers consuming from Week 2's `ThreadSafeQueue`, `submit` with `std::packaged_task`/`std::future` (values, `void`, exceptions), shutdown that drains and joins | Done |

## Build and test (whole repo)

```bash
cmake -S . -B build
cmake --build build -j
ctest --test-dir build --output-on-failure
```

This compiles every week with `-Wall -Wextra -Wpedantic -Wshadow
-Wconversion` and runs every `add_test()` in the repo (one per case:
construction, copy, move...), plus Week 4's leak checks (label
`memcheck`, see below).

### With sanitizers (ASan + UBSan)

```bash
cmake -S . -B build-asan -DENABLE_SANITIZERS=ON
cmake --build build-asan -j
ctest --test-dir build-asan --output-on-failure
```

Catches invalid memory accesses such as double free, use-after-free and
out-of-bounds (ASan) and undefined behavior (UBSan), with no external
dependencies. On Linux, ASan also includes LeakSanitizer, so leaks are
reported too.

### With ThreadSanitizer (Month 3)

```bash
cmake -S . -B build-tsan -DENABLE_TSAN=ON
cmake --build build-tsan -j
ctest --test-dir build-tsan -L 'mes3-.*' --output-on-failure
```

Reports data races and lock-order inversions as they happen, even when
the result happens to be right. It can't be combined with
`ENABLE_SANITIZERS` (ASan), so it uses its own build directory. See the
[Month 3, Week 1 README](mes3/semana1-concurrencia/dia1-5/README.md).

### Checking for leaks on macOS

Apple's clang does not support LeakSanitizer (`detect_leaks is not
supported on this platform`), so the ASan build above does **not**
detect leaks on macOS. Use the system `leaks` tool instead of
`valgrind` (which isn't available on Apple Silicon), on a normal build
without sanitizers:

```bash
for demo in build/semana*/*/demo_* build/mes2/*/*/demo_* build/mes2/*/*/examples/*demo_*; do
  leaks --atExit -- "$demo" 2>/dev/null | grep "leaks for"
done
```

Each line should report `0 leaks for 0 total leaked bytes`.

Week 4 automates this: `ctest --test-dir build -L memcheck` runs its
tests and demo under valgrind (if installed) or `leaks`, and fails if
anything leaks. See the [Week 4 README](semana4-imagebuffer/dia1-5/README.md).

### Running the demos (with console traces)

The `examples/` executables do print traces (`RAII_TRACE` / `BUFFER_TRACE`
where it applies), unlike the library and the tests:

```bash
./build/semana1-raii-smartpointers/dia1-3/demo_dia1_ownership
./build/semana1-raii-smartpointers/dia1-3/demo_dia2_unique_ptr
./build/semana1-raii-smartpointers/dia1-3/demo_dia3_shared_weak
./build/semana1-raii-smartpointers/dia4-5/demo_raii_buffer
./build/semana2-regla-de-cinco/dia1-5/demo_semana2
./build/semana3-stl-testing/dia1-5/demo_semana3
./build/semana4-imagebuffer/dia1-5/demo_imagebuffer
./build/mes2/semana1-templates/dia1-5/demo_dia1_function_templates
./build/mes2/semana1-templates/dia1-5/demo_dia2_class_templates
./build/mes2/semana1-templates/dia1-5/demo_dia3_constexpr_auto
./build/mes2/semana1-templates/dia1-5/demo_stack
./build/mes2/semana2-cmake/dia1-5/examples/stackcalc_demo_stack
./build/mes2/semana2-cmake/dia1-5/examples/stackcalc_demo_rpn "3 4 + 2 *"
./build/mes2/semana3-ringbuffer/dia1-5/examples/ringbuffer_demo
./build/mes3/semana1-concurrencia/dia1-5/demo_dia1_thread
./build/mes3/semana1-concurrencia/dia1-5/demo_dia2_mutex          # 'race' / 'deadlock' for the broken versions
./build/mes3/semana1-concurrencia/dia1-5/demo_dia3_condition_variable
./build/mes3/semana1-concurrencia/dia1-5/demo_productor_consumidor
./build/mes3/semana1-concurrencia/dia1-5/demo_multi_productor_consumidor
./build/mes3/semana2-threadsafe-queue/dia1-5/demo_dia1_atomic         # 'race' for the plain-int counter
./build/mes3/semana2-threadsafe-queue/dia1-5/demo_dia4_stress
./build/mes3/semana2-threadsafe-queue/dia1-5/demo_dia5_shutdown
./build/mes3/semana3-threadpool/dia1-5/pool_demo_dia2_workers
./build/mes3/semana3-threadpool/dia1-5/pool_demo_dia3_futures
./build/mes3/semana3-threadpool/dia1-5/pool_demo_dia4_sums
./build/mes3/semana3-threadpool/dia1-5/pool_demo_dia5_shutdown
```

## Note on the environment

If `cmake` fails to detect the compiler with a linker error about unknown
architectures in an SDK `.tbd` file (Command Line Tools out of sync with
the default SDK on macOS), pin a more stable SDK explicitly:

```bash
cmake -S . -B build -DCMAKE_OSX_SYSROOT="$(ls -d /Library/Developer/CommandLineTools/SDKs/MacOSX26*.sdk | sort -V | tail -1)"
```
