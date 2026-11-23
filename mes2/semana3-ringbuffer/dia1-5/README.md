# RingBuffer<T, N, Policy> — Month 2, Weeks 3-4

A fixed-capacity FIFO queue, header-only, C++17. It holds at most `N`
elements (`N` fixed at compile time, no heap allocation of its own), and
a compile-time **overflow policy** decides what happens when it's full:
reject the new element, or overwrite the oldest one.

Week 3 designed and built it; Week 4 (the Month 2 consolidation)
extended the tests, fixed what they found, polished the CMake project
so the library can be used without its tests, and wrote this README.
The folder keeps its Week 3 name so Git history follows one project.

**Status:** 140 tests (139 GoogleTest cases + 1 install/`find_package`
test), green on macOS (Apple Clang 21, libc++) and Linux (GCC 13.3,
libstdc++), also with ASan + UBSan; no leaks under valgrind / `leaks`.
Details in the [self-review](#self-review).

## For the reviewer

Suggested reading order:

1. [`include/ringbuffer/RingBuffer.hpp`](include/ringbuffer/RingBuffer.hpp)
   — the whole library (~300 lines, most of them comments).
2. [Design decisions](#design-decisions) below, and the three bugs Week 4
   found in Week 3's code: [Week 4, Day 5](#day-5--self-review-and-what-the-tests-found).
3. [`tests/test_typed.cpp`](tests/test_typed.cpp) (every behavior × 3 types × 2
   policies) and the random model test at the end of
   [`tests/test_overflow.cpp`](tests/test_overflow.cpp).
4. [`CMakeLists.txt`](CMakeLists.txt) and [`cmake/RingbufferInstall.cmake`](cmake/RingbufferInstall.cmake)
   — library vs consumers, install, `find_package`.

[Open questions](#open-questions-for-the-review) lists the decisions
I'm least sure about.

## Usage

```cpp
#include <ringbuffer/RingBuffer.hpp>

using ringbuffer::OverflowPolicy;
using ringbuffer::PushResult;
using ringbuffer::RingBuffer;

// Default policy: reject. Nothing is lost silently.
RingBuffer<Job, 64> jobs;
if (jobs.push(next_job) == PushResult::rejected) {
    // full: retry later, wait, or report
}
while (!jobs.empty()) {
    run(jobs.front()); // oldest first
    jobs.pop();
}

// Overwrite policy: keep the latest N.
RingBuffer<std::string, 100, OverflowPolicy::overwrite_oldest> recent_log;
recent_log.push("connected");   // never rejects; drops the oldest when full
```

| Member | What it does | Empty / bad index |
| --- | --- | --- |
| `push(const T&)`, `push(T&&)` | Adds at the back (newest). Returns `PushResult::stored`, `rejected` or `overwrote_oldest` | — |
| `pop()` | Removes and destroys the front (oldest) | throws `std::out_of_range` |
| `front()`, `back()` | Oldest / newest element, by reference (+ `const`) | throws `std::out_of_range` |
| `at(i)` | `i`-th element from the oldest (+ `const`) | throws `std::out_of_range` |
| `empty()`, `full()`, `size()` | State | — |
| `capacity()` | `N`; `static constexpr` | — |
| `clear()` | Destroys every element | — |
| `==`, `!=` | Same elements in the same order | — |

A rejected `push()` never touches its argument, not even an rvalue:
after `jobs.push(std::move(p))` returns `rejected`, `p` still owns its
object. A moved-from buffer is empty.

### From CMake

The target is `ringbuffer::ringbuffer` in all three cases:

```cmake
# a) Inside your project (copy, Git submodule, or FetchContent):
add_subdirectory(ringbuffer)            # tests and demo stay OFF
target_link_libraries(app PRIVATE ringbuffer::ringbuffer)

# b) Installed (cmake --install build --prefix /some/prefix):
find_package(ringbuffer 1.0 REQUIRED)   # with CMAKE_PREFIX_PATH=/some/prefix
target_link_libraries(app PRIVATE ringbuffer::ringbuffer)
```

Linking brings the include path and the C++17 requirement; nothing else
(no warning flags or definitions of this project) reaches your targets.

## Design decisions

| Decision | Why | Alternative given up |
| --- | --- | --- |
| `N` is a template parameter | Capacity is part of the type; `capacity()` is `constexpr`; slots live inside the object, no heap | Run-time capacity (`std::vector` storage) |
| `static_assert(N > 0)` | `% N` with `N = 0` is division by zero; fails at compile time instead | — |
| State = `head_` (oldest slot) + `size_` | `empty` is `size_ == 0`, `full` is `size_ == N`: no ambiguity | Read/write indices: `read == write` means both empty and full; needs a wasted slot or a flag |
| Wraparound with `% N`, in one function (`advance`) | One place to get right; for a power-of-2 `N` the compiler makes it a mask | Hand-written masks (only valid for powers of 2) |
| Slots are `std::array<std::optional<T>, N>` | `T` needs no default constructor; `pop()` destroys the element right away | `std::array<T, N>` (default-constructs `N` objects, popped ones stay alive); raw aligned storage (no per-slot `bool`, but all lifetime management by hand) |
| Overflow policy is a template parameter, `if constexpr` | Can't change halfway; two policies are two types; only `overwrite_oldest` requires `T` to be assignable | A run-time flag or a constructor argument |
| Default policy: `reject` | Silently dropping the oldest data must be asked for by name | Overwrite by default |
| `push()` returns `PushResult` (3 values) | Says exactly what happened, under either policy | `bool` (would mean different things per policy) |
| `push()` is not `[[nodiscard]]` | With `overwrite_oldest`, ignoring the result is the normal use | `[[nodiscard]]`: every overwrite call would need `(void)` — see [open questions](#open-questions-for-the-review) |
| `pop()` returns `void` | Same reason as `Stack`/`std::queue`: returning by value can lose the element if the copy throws | `std::optional<T> pop()` |
| Empty access throws `std::out_of_range` | Same error policy as `Stack` and `ImageBuffer` | Undefined behavior, like `std::queue` |
| `operator==` compares logical contents | Two buffers with `1 2 3` are equal however they wrapped | Comparing raw slots (wrong, tested) |
| Copy/move written by hand (Week 4) | Moved-from is empty; self-move is safe; copy assignment has the strong guarantee | The generated ones (Week 3); see below |

### Exception safety

| Operation | Guarantee |
| --- | --- |
| `push()` into a free slot | Strong: if `T`'s constructor throws, the buffer is unchanged (`emplace` into an empty slot, then `++size_`) |
| `push()` overwriting (`overwrite_oldest`) | Basic: `head_`/`size_` unchanged; the slot holds whatever `T`'s assignment left |
| Copy constructor | If a copy throws, the half-built buffer is destroyed (nothing leaks) |
| Copy assignment | Strong if `T`'s move constructor doesn't throw (copy into a temporary, then move in) |
| Move constructor / assignment | `noexcept` if `T`'s move constructor is |
| `pop()`, `clear()`, destructor | Don't throw (`clear()` is `noexcept`) |

## Running the tests

```bash
cd mes2/semana3-ringbuffer/dia1-5
mkdir build && cd build
cmake ..                 # first time: downloads GoogleTest 1.17.0
cmake --build .
ctest --output-on-failure
```

| Command | Runs |
| --- | --- |
| `ctest` | Everything (140) |
| `ctest -L mes2-semana3` | Week 3's tests |
| `ctest -L mes2-semana4` | Week 4's new files + the install test |
| `ctest -R typed` | One file (any part of the test name) |
| `ctest -R "string_reject"` | One configuration of the typed tests |
| `ctest -N` | List without running |

| File | Tests | Covers |
| --- | --- | --- |
| `tests/test_basico.cpp` | 12 | Simple push/pop, FIFO, empty/full, capacity, references, `const`, `at()` bounds, `clear()`, copy, `N = 1` |
| `tests/test_wraparound.cpp` | 6 | Indices past `N - 1`; 100 mixed steps against a `std::deque` model; equality across layouts |
| `tests/test_overflow.cpp` | 18 | Both policies when full: rejected push changes nothing (also 50 in a row, also after wrapping), keeps an rvalue; overwrite keeps the last `N`, counts what was lost, releases the old element; **random model test**: 10,000 operations per policy against a `std::deque` model |
| `tests/test_underflow.cpp` | 16 | Every accessor on empty, both policies: never used, drained, drained after wrapping, after `clear()`; 10 failed pops in a row don't corrupt `size_`; `at(size())`; error messages |
| `tests/test_tipos.cpp` | 9 | Special types: move-only, no default constructor, destruction counts, throwing copy (push and copy assignment), `sizeof` |
| `tests/test_typed.cpp` | 78 | 13 behaviors × {`int`, `std::string`, `Reading`} × {reject, overwrite} |
| `tests/header_alone.cpp` | (build) | The header compiles on its own; explicit instantiation compiles every member |
| `ringbuffer.install.FindPackageConsumer` | 1 | Installs, then a separate project does `find_package(ringbuffer 1.0)`, builds and runs; `find_package(ringbuffer 2.0)` is refused |

Options: `-DRINGBUFFER_WARNINGS_AS_ERRORS=ON`, `-DRINGBUFFER_ENABLE_SANITIZERS=ON`
(ASan + UBSan), `-DRINGBUFFER_USE_SYSTEM_GTEST=ON` (installed GoogleTest
instead of downloading). The tests are always compiled with the standard
library's bounds checks (`_GLIBCXX_ASSERTIONS`, libc++ hardening): see
[Week 3, Day 5](#day-5--adjustments-from-the-test-results).

From the repo root, everything is built and tested together; `ctest -L
mes2-semana3` / `-L mes2-semana4` select this project.

## Project layout

```
dia1-5/
├── CMakeLists.txt                   options, the library target, adds the consumers
├── cmake/
│   ├── RingbufferWarnings.cmake         warning flags, per target
│   ├── RingbufferDependencies.cmake     GoogleTest: reuse / find_package / FetchContent
│   ├── RingbufferInstall.cmake          install rules + package config
│   ├── ringbufferConfig.cmake.in        what find_package(ringbuffer) loads
│   └── RunConsumerTest.cmake            the install test (run by CTest)
├── include/ringbuffer/RingBuffer.hpp    THE LIBRARY
├── examples/                            demo (optional consumer)
└── tests/                               tests (optional consumer)
    └── consumer/                        a separate project using the installed package
```

The library target carries only what users need (include path,
`cxx_std_17`). Everything else is attached to the consumers: warning
flags (`ringbuffer_enable_warnings`, `PRIVATE`), the standard library
bounds checks, GoogleTest. Tests, demo and install rules default to ON
only when this is the top-level project; the repo root turns them on
explicitly before `add_subdirectory()`.

---

## Week 3 — Design and first tests

### Days 1-2 — Interface and internal logic

```
N = 4, after push 1..4, pop, pop, push 5, push 6:

  slot:    [0] [1] [2] [3]
  value:    5   6   3   4         head_ = 2 (slot of the oldest), size_ = 4
  order (oldest -> newest): 3 4 5 6
```

The next free slot is `(head_ + size_) % N`, the newest is
`(head_ + size_ - 1) % N`, and `pop()` moves `head_` one slot forward.
Both `push()` overloads call one `push_impl(U&& value)`, a forwarding
reference (Week 1, Day 1), so `std::forward<U>` copies from an lvalue
and moves from an rvalue. The decisions are in the
[table above](#design-decisions).

### Day 3 — Overflow policy

| Policy | When full | Typical use |
| --- | --- | --- |
| `reject` (default) | The new element is not stored; `PushResult::rejected` | A work queue where nothing may be lost silently |
| `overwrite_oldest` | The oldest is replaced; `PushResult::overwrote_oldest` | "The last N": a log, recent readings, undo history |

When full, the next free slot *is* the oldest (`head_`), so overwriting
assigns over it and moves `head_` forward. `push(buffer.front())` on a
full buffer is therefore a self-assignment, and works: the oldest
becomes the newest (tested).

### Day 4 — First CTest tests

Four GoogleTest executables (`basico`, `wraparound`, `overflow`,
`tipos`); `gtest_discover_tests()` calls `add_test()` once per `TEST`,
so each case is its own CTest test. The `std::deque` model test was the
most useful for the wraparound: it compares against a structure known
to be right instead of predicting values by hand.

### Day 5 — Adjustments from the test results

Bugs injected into a copy of the header, all caught:

| Bug injected | Caught by |
| --- | --- |
| No wraparound (`% N` removed) | 12-13 tests — see below |
| `back()` off by one | 14 tests |
| Overwrite doesn't advance `head_` | 3 overwrite tests |
| `pop()` doesn't destroy the element | `PopDestroysTheElement` |
| Value consumed before the full check | `RejectedRvalueIsNotMovedFrom` |
| `++size_` before `emplace()` | `ThrowingPushLeavesTheBufferUnchanged` |
| `operator==` compares raw slots | `EqualityIgnoresWhereTheDataSits` |

**Adjustment: standard library bounds checks in the tests.** Without
`% N`, the index runs past the `std::array`. `operator[]` doesn't check
it, and **ASan didn't report it** (macOS test build): `slots_` is
followed by `head_` and `size_` in the same object, so the write lands
in valid memory, just the wrong member. ASan watches whole allocations,
not members inside one (a 10-line program with the same layout shows
the same on both platforms). The tests failed only by luck of later
`EXPECT`s; `StoredUntilFull` passed while writing out of bounds. Now the
test targets define `_GLIBCXX_ASSERTIONS` (libstdc++: assertion with a
message) and `_LIBCPP_HARDENING_MODE=_LIBCPP_HARDENING_MODE_EXTENSIVE`
(libc++: `SIGTRAP`, exit 133). Each is ignored by the other library. The
same bug now stops at the exact access, in 13 tests.

**Also found:** a stale build can fake a result. A test binary still
had the previous injected bug after the header was restored, because
the header was rewritten in the same second as the last build and
macOS's `make` compares whole seconds. Every injection since `touch`es
the header first.

## Week 4 — Consolidation

### Day 1 — More overflow and underflow tests

- **`test_underflow.cpp` (new):** "empty" reached every way (never
  used, drained, drained after wrapping with `head_ != 0`, cleared),
  for both policies (a `TYPED_TEST` over the two buffer types). Every
  accessor must throw and leave the buffer usable. The key case:
  **10 failed `pop()`s in a row**. `size_` is unsigned, so a decrement
  below 0 would wrap around to a huge value and `full()` would turn
  true; the test checks `size() == 0` and `!full()` after them.
- **`test_overflow.cpp` (8 more):** 50 rejects in a row; reject when
  full after wrapping; with overwrite, `stored + overwrote_oldest`
  counts match exactly what was lost; whole laps; overwrite interleaved
  with pops; a move-only type that gets overwritten.
- **Random model test:** 10,000 operations per policy (60% pushes, so
  it lives near full), against a `std::deque` model of each policy,
  comparing the `PushResult`, `size()`, `full()` and every element after
  each step. The seed is fixed (`std::mt19937(2026)`), so a failure is
  reproducible on any machine.

### Day 2 — Different element types

`test_typed.cpp`: 13 behaviors (FIFO, copy vs move on push, overflow
per policy with `if constexpr`, underflow, many wraps, copy, move,
self-move, equality, clear...) for each of 6 configurations:
`int`, `std::string` and `Reading`, each with both policies.

`Reading` is the struct of our own: `{std::string sensor; double value;
int sequence;}`, with `operator==` (needed by `EXPECT_EQ` and by
`RingBuffer::operator==`) and `operator<<` (so a failure prints the
reading, not bytes). The `std::string` values are longer than the
small-string buffer, so they really live on the heap. Names come from a
name generator: `ctest -R Reading_overwrite` selects one configuration.

### Day 3 — Library / tests / example separation in CMake

| Before (Week 3) | After (Week 4) |
| --- | --- |
| Tests and demo ON by default, also as a subproject | ON only when top-level; a parent opts in |
| Include path: the source folder | `$<BUILD_INTERFACE:...>` / `$<INSTALL_INTERFACE:...>` |
| No install | `cmake --install` + `find_package(ringbuffer 1.0)` with version check |
| Header compiled only through the tests | `header_alone.cpp`: compiled alone, every member instantiated |

Checked by injecting packaging bugs:

| Packaging bug | Caught by |
| --- | --- |
| `cxx_std_17` removed from the library | Build fails (the consumer asks for C++14 on purpose) |
| Headers not installed | Install test: `install did not create include/ringbuffer/RingBuffer.hpp` |
| Plain source path instead of `BUILD_INTERFACE`/`INSTALL_INTERFACE` | Configure fails: CMake refuses to export a path inside the source tree |
| `#include <optional>` removed from the header | **Not caught** (see [limitations](#known-limitations)) |

And as a dependency: a scratch parent project that only does
`add_subdirectory()` + `target_link_libraries(app PRIVATE
ringbuffer::ringbuffer)` builds, downloads nothing and registers no
tests.

### Day 4 — README

This file: usage, design decisions, how to run the tests, and the log of
both weeks.

### Day 5 — Self-review, and what the tests found

Writing the typed tests found **three real bugs in Week 3's code**, all
in the copy/move operations that the compiler generated (Rule of 0).
They work slot by slot on `std::array<std::optional<T>, N>`, which is
fine for the array but not for the buffer's invariants:

1. **A moved-from buffer wasn't empty.** It kept its `size_`, with every
   element in a moved-from state: `while (!b.empty()) use(b.front());`
   would process moved-from strings. (12 failures: 2 tests × 6.)
2. **Self-move-assignment emptied the strings.** `buffer =
   std::move(buffer)` moves each `std::string` onto itself; libc++
   leaves a self-moved string empty. `size()` still said 2, but both
   elements were `""`: silent data loss. (4 failures: `std::string` and
   `Reading`, both policies.) Same result on Linux: Week 3's header
   with Week 4's tests fails the same 17 tests with libstdc++, so a
   self-moved `std::string` is left empty there too.
3. **A copy assignment that threw halfway caused undefined behavior.**
   The generated one assigns slot by slot, and `head_`/`size_` after the
   slots. If the 2nd copy threw, `head_`/`size_` still described the old
   contents while a slot had already been emptied by the assignment, so
   `front()` read an empty `optional`. The libc++ hardening added in
   Week 3 stopped the test there (`SIGTRAP`); without it, it would have
   been a silent read of garbage.

The fix: the five special members written by hand (well, four plus a
defaulted destructor), around one helper, `append_all_from()`, which
copies or moves the elements oldest-first into slots 0, 1, 2... and
increments `size_` after each one, so `size_` always counts exactly the
filled slots. Copy assignment is copy-then-move (strong guarantee), move
empties the source, and move assignment checks for self-assignment.

A fourth bug injected afterwards (`append_all_from` reading slot `i`
instead of `head_ + i`) was caught by only one test, by luck: no test
copied a buffer that had wrapped. `CopyAndMoveOfAWrappedBufferKeepTheOrder`
now covers it (7 failures with that bug).

| Bug injected into the new code | Caught by |
| --- | --- |
| Move constructor doesn't empty the source | `MovedFromIsEmptyAndReusable` (×6) |
| Move assignment without the self-check | `SelfMoveAssignmentKeepsTheContents` (×6) |
| Copy assignment element by element | `CopyAssignmentThatThrowsLeavesTheTargetUnchanged` |
| `append_all_from` ignores `head_` | `CopyAndMoveOfAWrappedBufferKeepTheOrder` (×6) + 1 |

Found on Linux only:

- **`-Wshadow` with GCC, 0 warnings with Clang.** Each typed test
  declared `using T = typename TestFixture::T;`, and the fixture had a
  member also called `T`. GCC warns that the local alias shadows it
  (with `-Werror`, `test_typed.cpp` didn't compile); Clang doesn't. The
  fixture's alias is now called `Value`.
- **Garbled typed-test names in `ctest`** with CMake before 4.4; only
  the display name (see [limitations](#known-limitations)).

Lesson for the month: "Rule of 0" is only correct when every member's
own copy/move keeps the *class's* invariants. Here the members were
fine one by one, but `head_`/`size_` describe the array, and the array
changes slot by slot.

## Self-review

Verified on macOS (Apple Clang 21, libc++, CMake 4.4) and Linux (Ubuntu
24.04, GCC 13.3, libstdc++, CMake 3.28, valgrind 3.22):

- [x] From scratch (`mkdir build && cd build && cmake .. && cmake
      --build .`) with `-DRINGBUFFER_WARNINGS_AS_ERRORS=ON`: no
      warnings, `ctest` 140/140, on both.
- [x] ASan + UBSan: 140/140 on both.
- [x] `-DRINGBUFFER_USE_SYSTEM_GTEST=ON` with Ubuntu's GoogleTest 1.14.0
      (Linux only): 140/140.
- [x] Demo and the 6 test executables: clean under valgrind (Linux)
      and `leaks` (macOS).
- [x] Install + `find_package` from a separate project: passes on both,
      standalone and from the repo root.
- [x] As a plain `add_subdirectory()` dependency: no tests, no download.
- [x] Oldest CMake: 140/140 with CMake 3.18.6 (Linux x86_64), the
      minimum declared in `CMakeLists.txt`, install test included.
- [x] Whole repo from the root: no warnings with `-Werror`, `ctest`
      214/214; with ASan + UBSan, 209/209 (the 5 Month 1 Week 4
      memcheck tests are skipped in that build); on both.
- [x] `[[nodiscard]]` on every accessor; `noexcept` on what can't
      throw, conditional `noexcept` on moves (`static_assert`ed).

### Known limitations

- **No iterators.** `at(i)` is the only way to walk the contents, and
  it checks the index every time. `begin()`/`end()` would allow range
  `for` and `<algorithm>`, but a ring buffer's iterator has to wrap
  around, so it's real work; left for later.
- **Not thread-safe.** One producer and one consumer on different
  threads need external locking. (A lock-free single-producer /
  single-consumer version would use atomic indices, and probably the
  "two counters" representation instead of `head_ + size_`.)
- **Typed test names in `ctest` need a recent CMake.** With a name
  generator (`int_reject`...), CMake 4.4 (macOS) lists
  `RingBufferTyped.StartsEmpty<int_reject>`. CMake 3.28, 3.29, 3.30 and
  4.0.3 (checked on Linux) assume typed suites end in a number (`/0`),
  so the name keeps GoogleTest's `# TypeParam = ...` comment and looks
  garbled. Only the display name is affected: each test still runs
  exactly its case (checked with `ctest -V`: `--gtest_filter=RingBufferTyped/int_reject.StartsEmpty`,
  `Running 1 test`), and `ctest -R int_reject` works on both.
- **`optional` costs memory**: `RingBuffer<int, 64>` is 528 bytes, not
  256 + 16, because each `std::optional<int>` is 8 bytes.
- **Copy and move are O(N)**, not O(1): the slots are inside the
  object, so there's no pointer to steal (same as `std::array`).
- **The header-alone check can't prove the includes are complete.**
  Removing `#include <optional>` still compiles, because another
  standard header includes it internally — on macOS (libc++). On
  Linux (libstdc++) the same header fails to compile (`'optional' is not
  a member of 'std'`), so building on both platforms catches it. A tool like
  include-what-you-use would catch it; not set up here.
- **Overwrite has only the basic guarantee** when `T`'s assignment
  throws.

### Open questions for the review

1. **`[[nodiscard]]` on `push()`.** Left out because the overwrite
   policy ignores the result on purpose. An alternative: separate
   names (`try_push()` returning `[[nodiscard]] bool` for reject,
   `push()` returning `void` for overwrite), chosen with `if constexpr`
   or `enable_if`. Worth the extra API?
2. **Throwing on empty vs undefined behavior.** Every access checks
   `size_`. For a hot path, an unchecked `front()` (like `std::queue`)
   plus a debug assertion might be preferred.
3. **`std::optional` slots vs raw storage.** Raw aligned storage would
   save the `bool` per slot, at the cost of managing lifetimes by hand.
   Week 4 already writes the copy/move members, so the extra work would
   be smaller now than it was in Week 3.

---

## Month 2 summary

| Week | Folder | What it built |
| --- | --- | --- |
| 1 | [`mes2/semana1-templates/dia1-5`](../../semana1-templates/dia1-5/README.md) | Template fundamentals; `Stack<T>` |
| 2 | [`mes2/semana2-cmake/dia1-5`](../../semana2-cmake/dia1-5/README.md) | A real CMake project; GoogleTest via `FetchContent`/`find_package`; RPN calculator on `Stack<double>` |
| 3-4 | this folder | `RingBuffer<T, N, Policy>`: design, policies, 140 tests, install + `find_package` |

Threads through the month: templates (non-type parameters, `if
constexpr`, forwarding references, lazy instantiation) are used by every
week after the first. Each week's claims say which platform they were
checked on, because results differed between macOS and Linux more than
once (`std::deque`'s `noexcept` move in Week 1, libc++'s self-moved
strings in Week 4). And every week injected bugs on purpose to check
the tests: that's what found the tests that passed for the wrong reason
or silently disappeared (Week 2), ASan's blind spot inside an object
(Week 3), and the three copy/move bugs (Week 4).
