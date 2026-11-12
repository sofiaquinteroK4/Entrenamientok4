# RingBuffer<T, N> — Month 2, Week 3

A fixed-capacity FIFO queue: it holds at most `N` elements, with `N`
fixed at compile time, and when it's full, a compile-time **overflow
policy** decides what `push()` does: reject the new element, or
overwrite the oldest one.

Uses the project skeleton from Week 2 (standalone CMake project,
namespaced targets, GoogleTest through `FetchContent`/`find_package`),
minus `src/`: `RingBuffer` is a template, so the library is header-only.

| Day | Topic | Where |
| --- | --- | --- |
| 1 | Interface design | [Day 1](#day-1--interface) |
| 2 | Read/write indices, wraparound | `include/ringbuffer/RingBuffer.hpp`, `tests/test_wraparound.cpp` |
| 3 | Overflow policy: overwrite oldest vs reject | `OverflowPolicy`, `tests/test_overflow.cpp` |
| 4 | First CTest tests: basic push/pop | `tests/test_basico.cpp` (+ the other three) |
| 5 | Adjustments from the test results | [Day 5](#day-5--adjustments-from-the-test-results) |

```
dia1-5/
├── CMakeLists.txt                    project(), options, the ringbuffer::ringbuffer target
├── cmake/                            warnings + GoogleTest (same as Week 2)
├── include/ringbuffer/RingBuffer.hpp the whole library
├── examples/demo_ringbuffer.cpp      both policies, printed step by step
└── tests/                            4 GoogleTest executables, 36 CTest tests
```

## Day 1 — Interface

```cpp
namespace ringbuffer {

enum class OverflowPolicy { reject, overwrite_oldest };
enum class PushResult { stored, rejected, overwrote_oldest };

template <typename T, std::size_t N, OverflowPolicy Policy = OverflowPolicy::reject>
class RingBuffer {
public:
    static constexpr size_type capacity() noexcept;  // N
    static constexpr OverflowPolicy policy = Policy;

    PushResult push(const T&);        // adds at the back (newest end)
    PushResult push(T&&);
    void pop();                       // removes the front (oldest); throws if empty

    T& front();                       // oldest  (+ const); throws if empty
    T& back();                        // newest  (+ const); throws if empty
    T& at(size_type i);               // i-th from the oldest (+ const); throws if out of range

    bool empty() const noexcept;
    bool full() const noexcept;
    size_type size() const noexcept;
    void clear() noexcept;
};

// + operator== / != (same elements, same order)
}
```

### Design decisions

- **`N` is a template parameter**, not a constructor argument. The
  capacity is part of the type: `RingBuffer<int, 4>` and
  `RingBuffer<int, 8>` are different types (Week 1, Day 2), and
  `capacity()` is `static constexpr`, usable in a `static_assert`
  without an object. The slots are inside the object, with no heap
  allocation: `sizeof(RingBuffer<int, 64>)` is 528 bytes, and
  `sizeof(RingBuffer<int, 3>)` is 40 (printed by the demo). The cost is
  that `N` can't be chosen at run time.
- **`static_assert(N > 0)`**: a capacity of 0 would make `% N` a
  division by zero. It fails at compile time, with a clear message.
- **FIFO, named like `std::queue`**: `push` at the back, `pop` from the
  front, `front()` = oldest, `back()` = newest. `at(i)` counts from the
  oldest, whatever slot it's physically in. It's there for tests and
  debugging, not for speed (it checks the index).
- **`pop()` returns `void`**, like `Stack::pop()` and `std::queue::pop()`
  (Week 1): read with `front()`, then `pop()`.
- **Empty buffer and bad index throw `std::out_of_range`**, the same
  error policy as `Stack` and `ImageBuffer`.
- **`operator==` compares the logical contents**: two buffers holding
  `1 2 3` are equal even if one has wrapped around and the other
  hasn't. Comparing the raw slots would be wrong (tested).

## Day 2 — Internal logic: indices and wraparound

```
N = 4, after push 1..4, pop, pop, push 5, push 6:

  slot:    [0] [1] [2] [3]
  value:    5   6   3   4         head_ = 2 (slot of the oldest), size_ = 4
  order (oldest -> newest): 3 4 5 6
```

- **State: `head_` (slot of the oldest) + `size_` (how many)**. The
  next free slot is `(head_ + size_) % N`, and the newest is
  `(head_ + size_ - 1) % N`. `pop()` moves `head_` forward one slot.
- **Why not two indices (read, write)?** With two indices, `read ==
  write` means both "empty" and "full". The usual fixes are a wasted
  slot (capacity `N - 1`) or an extra flag. A count has no ambiguity:
  empty is `size_ == 0`, full is `size_ == N`. (A third option, two
  counters that only grow and are reduced with `% N` when used, is
  common in lock-free queues; not needed here.)
- **Wraparound with `% N`**, in one place: `advance(index, steps)`.
  `N` is a compile-time constant, so when it's a power of 2 the
  compiler can turn the `%` into a bit mask by itself, with no special
  code.
- **Slots are `std::array<std::optional<T>, N>`**:
  - `std::array<T, N>` would construct `N` objects up front (so `T`
    needs a default constructor), and a popped element would stay alive
    until its slot was reused (a `shared_ptr` would keep its object
    alive, a file handle would stay open).
  - With `std::optional`, a slot is empty until `push()` constructs an
    element in it (`emplace`), and `pop()` destroys it right away
    (`reset`). `T` needs no default constructor. The cost: one `bool`
    per slot, plus padding (an `optional<int>` is 8 bytes, not 4).
  - Raw storage (`alignas(T) unsigned char[N * sizeof(T)]` + placement
    `new`) would avoid that cost, but needs the five special members by
    hand. With `optional`, the **Rule of 0** applies: copy and move are
    generated and correct.
- **Exception safety.** `push()` into a free slot uses `emplace()`: if
  `T`'s constructor throws, the slot stays empty and `size_` isn't
  incremented, so the buffer is exactly as before (strong guarantee,
  tested with `ThrowsOnCopy`). `pop()` and `clear()` don't throw.
- **Forwarding reference.** Both `push()` overloads call one
  `push_impl(U&& value)`, where `U&&` is a forwarding reference
  (Week 1, Day 1) and `std::forward<U>` copies from an lvalue and moves
  from an rvalue.

## Day 3 — Overflow policy

What should `push()` do when the buffer is full? It depends on the use:

| Policy | When full | Typical use |
| --- | --- | --- |
| `OverflowPolicy::reject` (default) | The new element is **not** stored; returns `PushResult::rejected` | A queue of work where nothing may be lost silently: the producer sees `rejected` and can retry, wait, or report |
| `OverflowPolicy::overwrite_oldest` | The oldest element is replaced; returns `PushResult::overwrote_oldest` | "The last N" of something: a log, recent sensor readings, an undo history |

Decisions:

- **A template parameter, not a run-time flag.** The policy is part of
  the type, so a buffer can't change behavior halfway, and two buffers
  with different policies can't be assigned to each other by accident
  (`static_assert` in `test_overflow.cpp`). Inside `push_impl`, `if
  constexpr` picks the branch at compile time (Week 1, Day 3): the
  other branch isn't even instantiated, so the reject policy doesn't
  require `T` to be assignable; only `overwrite_oldest` does.
- **Reject is the default**, because losing the *oldest* data silently
  is the more surprising behavior; it has to be asked for by name.
- **`push()` returns `PushResult`**, not `bool`. A `bool` would mean
  "stored" under one policy and "nothing lost" under the other; three
  named values say exactly what happened.
- **`push()` isn't `[[nodiscard]]`.** With `overwrite_oldest`, ignoring
  the result is the normal use (keep the last N, don't care what fell
  out), and every call would need a `(void)`. The cost: with `reject`,
  ignoring the result compiles silently. The tests always check it, or
  write `(void)` when the result doesn't matter to that test.
- **A rejected push doesn't touch the caller's object**, not even an
  rvalue: `push(std::move(p))` on a full buffer returns `rejected` and
  `p` still owns its object. The full check happens before anything is
  constructed or moved (tested with `std::unique_ptr`).
- **Overwriting assigns over the oldest slot**, then moves `head_`
  forward. The old element's resources are released at that moment
  (tested with `shared_ptr::use_count`). If the assignment throws,
  `head_` and `size_` are unchanged; the slot holds whatever `T`'s
  assignment left (basic guarantee, from `T`). `push(buffer.front())`
  on a full buffer is a self-assignment, and works: the oldest becomes
  the newest (tested).

## Day 4 — First CTest tests

`tests/test_basico.cpp` covers the plan's basic behavior: simple
push/pop, FIFO order, empty/full, capacity, `front()`/`back()` as
references, `const` access, errors on an empty buffer, `at()` bounds,
`clear()`, copy, and `N = 1`. The other three files go further:

| File | Tests | What it covers |
| --- | --- | --- |
| `test_basico.cpp` | 12 | Simple push/pop within the first `N` pushes (no wrap yet) |
| `test_wraparound.cpp` | 6 | Indices past `N - 1`: order after wrapping, `back()` after wrapping, 100 mixed steps checked against a `std::deque` model, `operator==` with different layouts, `clear()` after wrapping |
| `test_overflow.cpp` | 10 | Both policies: rejected push changes nothing and doesn't move from an rvalue; overwrite keeps the last `N`, releases the old element, self-overwrite |
| `test_tipos.cpp` | 8 | `std::string`, move-only `unique_ptr`, a type without a default constructor, `pop()`/`clear()`/destructor destroy elements, an empty buffer constructs nothing, strong guarantee on a throwing copy, `sizeof` |

Registration: each file is its own executable, and
`gtest_discover_tests()` calls `add_test()` once per `TEST` in it, so
each case is a separate CTest test, named `ringbuffer.<file>.<test>`
and labeled `mes2-semana3`:

```bash
ctest -L mes2-semana3            # this week (36 tests)
ctest -R overflow                # one file
ctest -N                         # list without running
```

The `std::deque` model test (`ManyLapsMatchStdDeque`) is the most
useful one for the wraparound: instead of predicting the expected
values by hand, it runs the same operations on a structure that is
known to be right, and compares after every step.

## Day 5 — Adjustments from the test results

As in previous weeks, bugs were injected into a copy of the header to
check that the tests catch them:

| Bug injected | Caught by |
| --- | --- |
| No wraparound (`% N` removed) | 12-13 tests in `wraparound`, `overflow` and `CapacityOne` — see below |
| `back()` off by one (`size_` instead of `size_ - 1`) | 14 tests |
| Overwrite doesn't advance `head_` | `PushOnFullReplacesTheOldest`, `KeepsTheLastNValues`, `OverwritingWithItsOwnOldestElement` |
| `pop()` doesn't destroy the element | `PopDestroysTheElement` |
| The value is consumed (moved) before the full check | `RejectedRvalueIsNotMovedFrom` |
| `++size_` before `emplace()` (no strong guarantee) | `ThrowingPushLeavesTheBufferUnchanged` |
| `operator==` compares the raw slots | `EqualityIgnoresWhereTheDataSits` |

### Adjustment: bounds checks in the standard library for the tests

The first row revealed a gap. Without `% N`, the index goes past the
end of the `std::array`, and:

- **`std::array::operator[]` doesn't check the index**, so it's
  undefined behavior, not an exception.
- **ASan didn't report it either** (the ASan build of the tests, on
  macOS). `slots_` is followed by `head_` and `size_` inside the same
  object, so the write lands in memory that is valid, just the wrong
  member. ASan only watches the boundaries of whole allocations, not of
  members inside one object. A 10-line program with the same layout (an
  `std::array` followed by a `size_t`, written one past the end) shows
  the same on both platforms: ASan stays silent and the program prints
  the corrupted member.
- The tests did fail, but only because the corrupted `head_`/`size_`
  made some later `EXPECT` wrong. `StoredUntilFull`, for example,
  **passed** while writing out of bounds.

The fix is in `tests/CMakeLists.txt`: the test targets are compiled
with the standard library's own bounds checks:

```cmake
target_compile_definitions(ringbuffer_test_${area} PRIVATE
  _GLIBCXX_ASSERTIONS                                        # libstdc++ (GCC, Linux)
  _LIBCPP_HARDENING_MODE=_LIBCPP_HARDENING_MODE_EXTENSIVE)   # libc++ (Clang, macOS)
```

Each macro is ignored by the other library. Now an index past `N`
stops the test at the exact access: on Linux with an assertion message
(`Assertion '__n < this->size()' failed`), on macOS with a trap
(`SIGTRAP`, exit code 133, no message). With the same bug, 13 tests now
fail instead of 12, `StoredUntilFull` included. They only apply to the
tests, not to users of the library, who choose their own hardening
level.

### Also found

- **A stale build can fake a result.** While checking these bugs, a
  test binary still contained the previous bug after the header was
  restored: the header was rewritten in the same second as the last
  build, and macOS's `make` compares file times in whole seconds, so it
  didn't rebuild. Every injection after that `touch`es the header first.
  In normal work, `cmake --build` after an edit is fine. It only
  matters when a script rewrites a file within a second of building.

## Build and run

From this folder (Week 2's Day 5 procedure):

```bash
cd mes2/semana3-ringbuffer/dia1-5
rm -rf build && mkdir build && cd build
cmake ..
cmake --build .
ctest --output-on-failure        # 36 tests
./examples/ringbuffer_demo
```

Same options as Week 2, with the `RINGBUFFER_` prefix:
`-DRINGBUFFER_WARNINGS_AS_ERRORS=ON`, `-DRINGBUFFER_ENABLE_SANITIZERS=ON`,
`-DRINGBUFFER_USE_SYSTEM_GTEST=ON`, `-DRINGBUFFER_BUILD_TESTS=OFF`.

From the repo root, it's built with everything else. It reuses the
GoogleTest that Week 2 already fetched (`if(TARGET GTest::gtest_main)`
in `cmake/RingbufferDependencies.cmake`) instead of fetching it twice.

## Self-review

Verified on macOS (Apple Clang 21, libc++) and on Linux (Ubuntu 24.04,
GCC 13.3, libstdc++, valgrind 3.22):

- [x] From scratch (`mkdir build && cd build && cmake .. && cmake
      --build .`) with `-DRINGBUFFER_WARNINGS_AS_ERRORS=ON`: no
      warnings, `ctest` 36/36, on both.
- [x] ASan + UBSan: 36/36 on both.
- [x] `-DRINGBUFFER_USE_SYSTEM_GTEST=ON` with Ubuntu's GoogleTest 1.14.0
      (Linux only): 36/36.
- [x] Demo and test executables: clean under valgrind (Linux) and
      `leaks` (macOS).
- [x] Whole repo from the root: no warnings with `-Werror`, `ctest`
      110/110; with ASan + UBSan, 105/105 (the 5 Week 4 memcheck tests
      are skipped in that build); on both.
- [x] Oldest CMake: 36/36 with CMake 3.18.6 (Linux x86_64), the
      minimum declared in `CMakeLists.txt`.
- [x] `[[nodiscard]]` on every accessor; `noexcept` on what can't throw.
