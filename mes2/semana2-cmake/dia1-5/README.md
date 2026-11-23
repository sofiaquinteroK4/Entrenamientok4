# stackcalc — CMake Project Structure (Month 2, Week 2)

Week 1's `Stack<T>`, moved into a real CMake project: separate
`include/`, `src/`, `tests/` and `examples/`, named library targets,
and an external dependency (GoogleTest). The project builds on its own
from this folder, and also as part of the whole repo.

`Stack<T>` is header-only (it's a template), which would leave `src/`
empty. So the project also has a small compiled library: an RPN
calculator (`evaluate_rpn("3 4 + 2 *")` → `14`) that uses
`Stack<double>` inside. It gives `src/` a real `.cpp` and shows how a
compiled library and a header-only one link together.

| Day | Topic | Where |
| --- | --- | --- |
| 1 | Project layout | The whole folder (see below) |
| 2 | Targets: `add_library`, `add_executable`, `target_link_libraries` | `src/`, `examples/` and `tests/` `CMakeLists.txt` |
| 3 | External dependencies: `FetchContent` / `find_package` | `cmake/StackcalcDependencies.cmake` |
| 4 | `Stack<T>` in the new skeleton | `include/stackcalc/Stack.hpp`, `tests/test_stack.cpp` |
| 5 | Clean build from scratch | [Day 5](#day-5--clean-build-from-scratch) |

## Day 1 — Project layout

```
dia1-5/
├── CMakeLists.txt              top level: project(), options, adds the subdirectories
├── cmake/
│   ├── StackcalcWarnings.cmake     stackcalc_enable_warnings(<target>)
│   └── StackcalcDependencies.cmake GoogleTest (FetchContent or find_package)
├── include/stackcalc/          PUBLIC headers: what users of the libraries include
│   ├── Stack.hpp                   Stack<T> (header-only)
│   └── rpn.hpp                     evaluate_rpn() declaration
├── src/
│   ├── CMakeLists.txt              the two library targets
│   └── rpn.cpp                     evaluate_rpn() definition (compiled)
├── examples/
│   ├── CMakeLists.txt
│   ├── demo_stack.cpp
│   └── demo_rpn.cpp
└── tests/
    ├── CMakeLists.txt              one GoogleTest executable, discovered by CTest
    ├── test_stack.cpp
    └── test_rpn.cpp
```

What each folder is for:

- **`include/stackcalc/`** — the public interface. The extra
  `stackcalc/` level means code includes `"stackcalc/Stack.hpp"`, not
  `"Stack.hpp"`: once the project is used by others, the file name
  can't collide with another library's `Stack.hpp`. The namespace
  `stackcalc` does the same for the C++ names.
- **`src/`** — compiled sources and private details. Helpers in
  `rpn.cpp` live in an anonymous namespace, so they don't exist outside
  that file. A header that only `src/` needs would also go here, not in
  `include/`.
- **`tests/`** and **`examples/`** — consumers of the libraries, like
  any outside user: they only link to the targets. Each can be turned
  off (`-DSTACKCALC_BUILD_TESTS=OFF`, `-DSTACKCALC_BUILD_EXAMPLES=OFF`),
  so someone who only wants the library doesn't download GoogleTest.
- **`cmake/`** — CMake helper modules, so the top-level
  `CMakeLists.txt` only shows the structure.
- **The build happens outside the sources** (`build/`, ignored by Git):
  deleting it always gives a clean start.

Compared with Month 1, where each week was a few `add_executable()`
calls under the repo's root project, this folder has its own
`project()` and doesn't depend on anything set by the root (warnings,
C++ standard, `enable_testing()`). The top level checks whether it is
the main project (`CMAKE_SOURCE_DIR STREQUAL PROJECT_SOURCE_DIR`): only
then does it set the build type and offer the sanitizers option,
because when it's included from the repo root, those choices belong to
the root.

## Day 2 — Targets

A **target** is something CMake builds (a library, an executable), with
**usage requirements** attached: include directories, compile
features, definitions, flags and other libraries. `target_*()` commands
attach them, and the keyword says who they apply to:

| Keyword | Used to build the target itself | Passed on to whoever links to it |
| --- | --- | --- |
| `PRIVATE` | Yes | No |
| `INTERFACE` | No | Yes |
| `PUBLIC` | Yes | Yes |

The project's targets:

```
stackcalc_tests ──PRIVATE──► stackcalc::stack   (INTERFACE: include/, C++17)
       │         ──PRIVATE──► stackcalc::rpn ──PRIVATE──► stackcalc::stack
       │                         (PUBLIC: include/, C++17)
       └────────PRIVATE──► GTest::gtest_main
stackcalc_demo_stack ──► stackcalc::stack
stackcalc_demo_rpn   ──► stackcalc::rpn
```

- **`add_library(stackcalc_stack INTERFACE)`** — a header-only library
  compiles nothing; it only carries `INTERFACE` requirements: the
  include directory and `cxx_std_17`.
- **`add_library(stackcalc_rpn rpn.cpp)`** — a compiled library. With
  no `STATIC`/`SHARED` keyword, it's static by default and shared with
  `-DBUILD_SHARED_LIBS=ON`, without editing the file (both checked, see
  Day 5).
  - Its include directory is `PUBLIC`: `rpn.cpp` needs it, and so does
    anyone who includes `rpn.hpp`.
  - It links to `stackcalc::stack` `PRIVATE`: `rpn.cpp` uses
    `Stack<double>`, but `rpn.hpp` doesn't mention it, so users of
    `stackcalc::rpn` don't inherit it.
  - Caveat: both libraries share the `include/` folder, so a target
    linked only to `stackcalc::rpn` *could* still `#include
    "stackcalc/Stack.hpp"`. `PRIVATE` states the intent and stops
    anything else `stackcalc::stack` might carry later (definitions,
    flags) from leaking. Fully separating them would need a separate
    include folder per library.
- **`add_executable(...)` + `target_link_libraries(... PRIVATE ...)`**
  — the demos and the tests only link; the include path and C++17
  arrive through the libraries, and aren't repeated.
- **`ALIAS` targets** (`stackcalc::stack`, `stackcalc::rpn`): other
  targets link to the namespaced name. A name with `::` can only be a
  target, so a typo fails at configure time ("target not found")
  instead of being passed to the linker as `-lstackcalc_stak`. It's
  also the name an installed package would export, so code that uses
  the library doesn't change if it later comes from `find_package`.
- **`target_compile_features(... cxx_std_17)`** instead of
  `set(CMAKE_CXX_STANDARD 17)`: the requirement travels with the
  target, so whoever links to it gets at least C++17.
- **Warnings per target**: `stackcalc_enable_warnings(<target>)` adds
  the repo's flags `PRIVATE` to each of our targets, so they don't
  apply to GoogleTest's code or spread to users. Month 1's root
  `add_compile_options()` applies them to every target in every
  subdirectory instead.

## Day 3 — External dependencies

GoogleTest is the only dependency, and only the tests use it.
`cmake/StackcalcDependencies.cmake` can get it in two ways:

| | `FetchContent` (default) | `find_package` (`-DSTACKCALC_USE_SYSTEM_GTEST=ON`) |
| --- | --- | --- |
| How | Downloads the source at configure time and builds it as part of this project | Uses a copy already installed (`apt install libgtest-dev`, `brew install googletest`, vcpkg, Conan...) |
| Version | Exactly the pinned one (1.17.0), on every machine | Whatever is installed (Ubuntu 24.04's is 1.14.0) |
| Needs | Network on the first configure of each build directory | GoogleTest installed beforehand |
| Build time | Compiles GoogleTest once per build directory | Nothing extra |
| Fits | Reproducible builds, CI, a fresh checkout that "just works" | Distro packages, offline machines, a package manager |

Both provide the same target, `GTest::gtest_main`, so
`tests/CMakeLists.txt` doesn't change with the choice.

Details:

- **Pinned with `URL_HASH SHA256=...`.** If the file ever changed (or
  were tampered with), the configure step fails instead of building
  something else. A Git tag alone can be moved; a hash can't.
- **GoogleTest's options are set before `FetchContent_MakeAvailable`**:
  `INSTALL_GTEST OFF` (don't install it with our project) and
  `BUILD_GMOCK OFF` (not used).
- **Offline builds:** `-DFETCHCONTENT_SOURCE_DIR_GOOGLETEST=<path to an
  extracted googletest>` uses a local copy instead of downloading.
- **The tests are discovered, not listed by hand.** There is one test
  executable, and `gtest_discover_tests()` asks it for its tests and
  registers each one in CTest (50 in total), so `ctest` reports every
  case by name and `ctest -R Rpn` runs a subset. With `DISCOVERY_MODE
  PRE_TEST`, that list is read when `ctest` runs, not during the build.

### GoogleTest instead of `CHECK`

Month 1 and Week 1 used the repo's own `CHECK` macro. GoogleTest gives
the same idea (`EXPECT_*` records a failure and keeps going, like
`CHECK`) plus:

- **`ASSERT_*`**: stops the current test, for preconditions the rest of
  it depends on.
- **`TYPED_TEST`**: one test body that runs once per type (named by a
  name generator; see the [Month 2, Week 4 README](../../semana3-ringbuffer/dia1-5/README.md#known-limitations)
  for how CMake versions before 4.4 display those names).
  `StackTypedTest` runs every case with `int`, `double`, `std::string`
  and `bool`; Week 1 needed a separate function per type.
- **`TEST_P`**: one test body run once per row of a table. Each valid
  RPN expression is its own CTest test, with the expression in the name.
- **`TEST_F`** (fixtures): `SetUp()` resets `Tracked`'s counters before
  each test, instead of every test doing it by hand.
- **Failure messages that show the values**: `EXPECT_EQ(a, b)` prints
  both sides.

## Day 4 — `Stack<T>` in the new skeleton

- **`Stack.hpp` is the same class as Week 1**, in the `stackcalc`
  namespace and at `include/stackcalc/`. No `Stack.cpp`: a template
  must be visible wherever it's instantiated, so the definition stays
  in the header (Week 1, Day 1). That's why `stackcalc::stack` is an
  `INTERFACE` library.
- **The tests were ported to GoogleTest** (`tests/test_stack.cpp`), and
  cover the same behaviors as Week 1: LIFO order, `top()` as a
  reference (also `bool`'s proxy), empty stack throws, copy
  independence, equality, a type without `operator==`, a move-only
  type, copy/move counts with `Tracked`, `noexcept` move and
  `std::vector<Stack<T>>` reallocation.
- **`evaluate_rpn()` is a real user of the stack**: push numbers, pop
  two for each operator, push the result. Its errors:
  `std::invalid_argument` for malformed input (empty, unknown token,
  operator without two operands, values left over, `inf`/`nan`/`1e999`)
  and `std::domain_error` for division by zero or a result that
  overflows (`1e308 10 *`).

### How we know the tests are useful

Each bug was injected into a copy of the project, and at least one test
caught it:

| Bug injected | Caught by |
| --- | --- |
| Operands swapped (`rhs` popped second) | 5 tests, e.g. `Evaluates/"10 4 -"`, `Evaluates/"8 2 /"` |
| No check for values left over | `RpnErrorTest.ValuesLeftOver` |
| A partly numeric token accepted (`"3x"` read as 3) | `TokenThatIsNotANumber`, `MessageNamesTheBadToken` |
| No division-by-zero check | `RpnErrorTest.DivisionByZero`, **only after checking the message** (see below) |
| `Stack::top()` reads the bottom | 15 tests, `Stack` and RPN |

Two things found while doing this, both fixed:

- **A test that passed for the wrong reason.** Without its own check,
  `1 / 0` gives `inf`, and the "result out of range" check throws
  `std::domain_error` anyway, so `EXPECT_THROW(..., domain_error)`
  still passed. The test now also checks the message says "division by
  zero".
- **A test that silently disappeared.** The valid-expressions table has
  11 rows, but `ctest` listed 10. `gtest_discover_tests()` puts each
  parameter's printed value in the CTest name, and the raw newline in
  `"  1\t2\n+  "` broke the discovery for that row: it never ran.
  `PrintTo()` now escapes tabs and newlines, and `ctest -N` lists all
  50 tests. Lesson: after adding tests, check that the count went up.

## Day 5 — Clean build from scratch

From this folder, exactly as in the plan:

```bash
cd mes2/semana2-cmake/dia1-5
rm -rf build && mkdir build && cd build
cmake ..
cmake --build .
ctest --output-on-failure        # 50 tests
./examples/stackcalc_demo_rpn "3 4 + 2 *"
./examples/stackcalc_demo_stack
```

Other configurations:

```bash
cmake .. -DSTACKCALC_WARNINGS_AS_ERRORS=ON   # -Werror on our targets
cmake .. -DSTACKCALC_ENABLE_SANITIZERS=ON    # ASan + UBSan
cmake .. -DSTACKCALC_USE_SYSTEM_GTEST=ON     # installed GoogleTest
cmake .. -DBUILD_SHARED_LIBS=ON              # libstackcalc_rpn.so / .dylib
cmake .. -DSTACKCALC_BUILD_TESTS=OFF         # library + demos only, no download
```

From the repo root, it's built with everything else (`ctest -L
mes2-semana2` runs only this week).

### Self-review

Verified on macOS (Apple Clang, CMake 4.4) and on Linux (Ubuntu 24.04,
GCC 13.3, CMake 3.28, valgrind 3.22), each in a fresh copy of the
folder:

- [x] `mkdir build && cd build && cmake .. && cmake --build .` from
      scratch, with `-DSTACKCALC_WARNINGS_AS_ERRORS=ON`: no warnings,
      `ctest` 50/50, on both.
- [x] ASan + UBSan build: 50/50 on both.
- [x] `-DBUILD_SHARED_LIBS=ON`: builds a shared library, 50/50 on both.
- [x] `-DSTACKCALC_USE_SYSTEM_GTEST=ON` with Ubuntu's GoogleTest 1.14.0
      (Linux only; not installed on the Mac): 50/50.
- [x] Oldest CMake: configures, builds and passes 50/50 with CMake
      3.18.6 (Linux x86_64, Kitware's binary), the minimum declared in
      `CMakeLists.txt`. Note: `ctest --test-dir build` needs CMake 3.20;
      with older versions, run `ctest` from inside `build/` as above.
- [x] Demos and test executable clean under valgrind (Linux) and
      `leaks` (macOS).
- [x] Whole repo from the root: no warnings with `-Werror`, `ctest`
      74/74, and green with ASan + UBSan, on both.
