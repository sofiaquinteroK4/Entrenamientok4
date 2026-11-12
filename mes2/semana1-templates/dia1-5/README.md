# Template Fundamentals — Month 2, Week 1

Days 1-3 are theory: each one has notes below, a demo in `examples/`
that runs every rule, and compile-time checks in
`tests/test_deduccion.cpp`. Days 4-5 build and test `Stack<T>`, a basic
class template.

| Day | Topic | Code |
| --- | --- | --- |
| 1 | Function templates: syntax, type deduction | `examples/demo_dia1_function_templates.cpp` |
| 2 | Class templates; differences from function templates | `examples/demo_dia2_class_templates.cpp` |
| 3 | `constexpr` and `auto`: when they add real value | `examples/demo_dia3_constexpr_auto.cpp` |
| 4 | `Stack<T>`: `push`, `pop`, `top` | `include/Stack.hpp`, `examples/demo_stack.cpp` |
| 5 | Tests with different types | `tests/` (4 CTest tests, label `mes2-semana1`) |

## Day 1 — Function templates

### Syntax

```cpp
template <typename T>          // `class T` means exactly the same
const T& max_of(const T& a, const T& b) {
    return (a < b) ? b : a;
}
```

- A template is a recipe, not a function. The compiler **instantiates**
  a real function (`max_of<int>`, `max_of<std::string>`...) for each
  set of template arguments it's used with.
- The template's requirements are implicit: `max_of` needs `T` to have
  `operator<`. If it doesn't, the error appears at the point of
  instantiation, often with a long message pointing inside the template.
  (C++20 concepts make these requirements explicit; that comes later.)
- The definition must be visible wherever the template is used, so
  templates live in headers. `Stack.hpp` is header-only for this reason.

### Type deduction

The compiler deduces `T` by matching each argument's type against its
parameter type. The rules depend on how the parameter is declared, and
`tests/test_deduccion.cpp` checks each one with `static_assert`:

| Parameter | Argument | `T` is | Rule |
| --- | --- | --- | --- |
| `T` (by value) | `const int&` | `int` | References and top-level `const` are dropped: it's a copy |
| `T` | `int[3]` | `int*` | Arrays (and functions) decay to pointers |
| `T` | `"hi"` | `const char*` | A string literal is an array, so it decays too |
| `T&` | `const int` | `const int` | `const` is kept: the template can't modify the caller's object |
| `T&` | `int[3]` | `int[3]` | No decay: the size is part of the type |
| `const T&` | `const int` | `int` | The `const` is already in the parameter |
| `T&&` (forwarding) | lvalue `int` | `int&` | Special rule: `T&&` with a deduced `T` binds to everything |
| `T&&` | rvalue `42` | `int` | |

Other things to know:

- **No conversions while deducing.** `max_of(1, 2.5)` doesn't compile:
  `T` is deduced as `int` from the first argument and `double` from the
  second, and the compiler doesn't try converting either. Fixes: give
  `T` explicitly (`max_of<double>(1, 2.5)`, then `1` converts), or use
  two parameters (`template <typename T, typename U>`).
- **A parameter that only appears in the return type can't be
  deduced.** `convert<To>(value)` has to be called as
  `convert<int>(3.9)`. Explicit arguments fill the parameters from left
  to right, so the ones the caller must write go first.
- **Non-type parameters** are compile-time values, and can be deduced
  too: `template <typename T, std::size_t N> size_t
  array_size(const T (&)[N])` gets `N = 4` from an `int[4]`.
- **Overloading.** A non-template function and a template can coexist.
  For an exact match, the non-template wins: `describe(42)` calls
  `describe(int)`, but `describe(42L)` picks the template (exact match
  with `T = long`, while `describe(int)` would need a conversion).
  `describe<>(42)` forces the template.

## Day 2 — Class templates

### Syntax

```cpp
template <typename T>
class Box {
public:
    explicit Box(T value) : value_(std::move(value)) {}
    const T& get() const noexcept { return value_; }
private:
    T value_;
};
```

Inside the class, `Box` alone means `Box<T>` (the *injected class
name*): `Stack.hpp`'s `operator==(const Stack&, const Stack&)` takes
`Stack<T>`.

### Differences from function templates

| | Function templates | Class templates |
| --- | --- | --- |
| Template arguments | Deduced from the call's arguments | Before C++17, always written (`Box<int>`). Since C++17, deduced from the constructor (CTAD: `Box b(2.5)` is `Box<double>`) |
| What gets instantiated | The whole function, when it's called | Only the members that are used (see below) |
| Specialization | Full only; overloading is used instead of partial | Full (`TypeName<int>`) and partial (`TypeName<T*>`, any pointer) |
| Static data | `static` locals, one per instantiation | `static` members, one per instantiation: `Box<int>::created` and `Box<double>::created` are different variables |
| Result | A family of functions with the same name (overloads) | A family of unrelated types: `Box<int>` and `Box<long>` can't be assigned to each other |

**Members are only instantiated when used.** `Box<T>::doubled()` uses
`value_ + value_`, but `Box<NoPlus>` compiles fine as long as nobody
calls `doubled()`. The same mechanism lets `std::vector<T>` hold types
that can't be compared (its `operator<` is never instantiated for
them), and it's why `Stack<Point>`
works in `test_tipos.cpp` even though `Point` has no `operator==`:
`Stack`'s own `operator==` is never instantiated for it.

**Default arguments and non-type parameters** work like in functions:
`template <typename T = int, std::size_t N = 3> struct FixedArray`
gives `FixedArray<>` = `FixedArray<int, 3>`, like `std::array<T, N>`.

**Dependent names need `typename`.** Inside a template, a name that
depends on `T`, like `std::vector<T>::reference`, could be a type or a
static member; the compiler can't know until `T` is known. `typename`
says it's a type. `Stack.hpp` needs it:

```cpp
using reference = typename std::vector<T>::reference;
```

## Day 3 — `constexpr` and `auto`

### `constexpr`

- A `constexpr` **variable** is a constant known at compile time.
- A `constexpr` **function** *can* run at compile time when its
  arguments are constants, and runs at run time otherwise. Same code,
  two uses: `factorial(10)` inside a `static_assert` or a template
  argument is computed by the compiler; `factorial(n)` with a run-time
  `n` is a normal call.
- `if constexpr` (C++17) chooses a branch at compile time inside a
  template, and the other branch isn't even instantiated: `describe<T>`
  can call `value.size()` in one branch and `std::to_string(value)` in
  the other.

When it adds real value:

- **Checks that run at build time**: `static_assert(factorial(5) ==
  120)`. A bug breaks the build instead of a test at run time.
  `test_deduccion.cpp` is all of this.
- **Tables computed once by the compiler** instead of hand-typed magic
  numbers (`make_squares()` in the demo).
- **Values a template needs** (array sizes, non-type arguments), which
  must be compile-time constants.
- **`if constexpr` instead of specializations or overloads** when only
  a small part of a template differs per type.

When it doesn't: marking a function `constexpr` that's never used in a
constant expression adds nothing, and it's a promise in the API (you
can't later add something non-constexpr to it without breaking
callers). `Stack` has no `constexpr` members: `std::vector` is only
usable in constant expressions from C++20, and the repo is C++17.

### `auto`

`auto` deduces the type with **the same rules as a by-value template
parameter** (Day 1), and `auto&` like `T&`:

```cpp
const int& r = x;
auto a = r;      // int: reference and const dropped (a copy)
auto& b = cx;    // const int&: const kept
auto c = array;  // int*: decays
```

When it adds real value:

- **Long or unspellable types**: iterators
  (`std::map<std::string, std::vector<int>>::const_iterator`), lambdas
  (their type has no name), structured bindings (`for (const auto&
  [name, list] : scores)`).
- **When the type is already written on the right**: `auto p =
  std::make_unique<Foo>()`, `auto n = static_cast<int>(x)`.
- **Avoiding accidental conversions**: `auto n = v.size()` is always
  the right type; `int n = v.size()` narrows (and `-Wconversion` warns).
- **Generic code**, where the type depends on `T`
  (`auto max_mixed(const T&, const U&)` in the Day 1 demo).

Pitfalls:

- `auto x = v[0]` is a **copy**. To modify the element, use `auto&`.
  The demo edits both a copy and a reference and only the reference
  changes `names[0]`.
- `auto x = {1, 2, 3}` is a `std::initializer_list<int>`, not a
  container.
- Proxies: `auto b = bits[0]` with a `std::vector<bool>` stores the
  proxy object, not a `bool`.
- Readability: `auto result = compute();` hides what `result` is. If
  the type isn't obvious from the line, write it.

## Day 4 — `Stack<T>`

```cpp
template <typename T>
class Stack {
public:
    using value_type = T;
    using size_type = std::size_t;
    using reference = typename std::vector<T>::reference;            // T& (except bool)
    using const_reference = typename std::vector<T>::const_reference;

    void push(const T& value);   // copies
    void push(T&& value);        // moves (works with move-only types)
    void pop();                  // throws std::out_of_range if empty
    reference top();             // throws std::out_of_range if empty
    const_reference top() const;
    bool empty() const noexcept;
    size_type size() const noexcept;
};

template <typename T> bool operator==(const Stack<T>&, const Stack<T>&);  // + !=
```

### Design decisions

- **Elements in a `std::vector<T>`, Rule of 0.** The compiler generates
  the five special members, and they're correct. Month 1 practiced
  writing them by hand; this week is about the template.
- **Why `std::vector` and not `std::deque`** (the default of
  `std::stack`): `vector`'s move constructor is `noexcept` everywhere,
  `deque`'s isn't on libstdc++ (GCC/Linux), where it allocates. With a
  `deque`, `std::vector<Stack<T>>` would *copy* every element of every
  stack each time it reallocates. Checked by `static_assert` and by
  `vector_of_stacks_moves_on_reallocation` (see Day 5).
- **`top()` returns `reference`, not `T&`.** `std::vector<bool>` stores
  bits and hands out a proxy object instead of a `bool&`; with `T&`,
  `Stack<bool>::top()` doesn't compile. Using the container's own
  `reference` type is what `std::stack` does. For every other `T` it's
  exactly `T&` (checked with `static_assert` in `test_tipos.cpp`).
- **`push` has two overloads**, `const T&` (copy) and `T&&` (move),
  like `std::vector::push_back`. `Stack<std::unique_ptr<int>>` only
  works thanks to the second one.
- **`pop()` returns `void`**, like `std::stack`. If it returned the
  element by value and copying or moving it out threw, the element
  would already be removed and would be lost. Read with `top()`, then
  `pop()`. For move-only types: `auto x = std::move(stack.top());
  stack.pop();`.
- **`top()`/`pop()` on an empty stack throw `std::out_of_range`.**
  `std::stack` makes it undefined behavior; here safety comes first, as
  with `ImageBuffer::at()`.
- **`operator==` is a hidden friend** (defined inside the class), so it
  can read `items_`. Its body is only instantiated when it's used, so
  `Stack<Point>` compiles without `Point::operator==`.
- **Exception safety comes from `std::vector`**: `push_back` gives the
  strong guarantee (if it throws, the stack is unchanged), and
  `pop_back` doesn't throw.

## Day 5 — Tests with different types

The plan asks for "manual tests": tests written by hand, with the
repo's own `CHECK` helper (no external framework), registered in CTest.
Each test function covers one behavior and follows arrange-act-assert.

| CTest test | File | What it checks |
| --- | --- | --- |
| `stack_basico` | `tests/test_basico.cpp` | `Stack<int>`: starts empty, `push` puts on top, LIFO order, `top()` is a reference, `const` overload, `top()`/`pop()` on empty throw and leave the stack usable, reusable after emptying, `==` compares elements in order |
| `stack_tipos` | `tests/test_tipos.cpp` | **Different `T`:** `std::string` (owns heap memory; an lvalue is copied), `Point` (user type with no `operator==`), `bool` (`vector<bool>` proxy), `std::unique_ptr<int>` (move-only: push, read, take back out), `Stack<Stack<int>>` (a copy inside the outer stack) |
| `stack_copia_movimiento` | `tests/test_copia_movimiento.cpp` | Counts copies/moves with `Tracked`: `push(lvalue)` copies once, `push(rvalue)` doesn't copy; copy of a `Stack` is independent; copy assignment; moving a `Stack` doesn't copy or move its elements (same address); moved-from stack is reusable; `noexcept` moves (`static_assert`) and `std::vector<Stack<T>>` moves on reallocation |
| `stack_deduccion` | `tests/test_deduccion.cpp` | The Day 1-3 rules as `static_assert`s: deduction by value / by reference / forwarding reference, CTAD, `auto` = template deduction, `constexpr` at compile and run time, one static member per instantiation |

The moved-from test doesn't check that the source is empty: the
standard only promises a "valid but unspecified" moved-from
`std::vector`. It assigns a new value first and then uses it.

### How we know the tests are useful

Each bug was injected into a copy of `Stack.hpp`, and at least one test
caught it:

| Bug injected | Caught by |
| --- | --- |
| `push(T&&)` copies instead of moving | `stack_tipos` doesn't compile (`unique_ptr` copy), `stack_copia_movimiento` (`Tracked::copies == 0`) |
| `pop()` without the empty check | `stack_basico` (`pop() did not throw`); with ASan + UBSan, also reported as UB inside `vector` |
| `top()` returns `T&` instead of `reference` | `stack_tipos` doesn't compile (`Stack<bool>`) |
| `top()` reads the bottom (`front()` instead of `back()`) | All three `Stack` tests (LIFO order) |
| `operator==` only compares sizes | `stack_basico` (`a != reversed`) |
| `std::deque` instead of `std::vector` | **Only on Linux:** `stack_copia_movimiento` doesn't compile (`static_assert` on `noexcept` move); without the `static_assert`, `vector_of_stacks_moves_on_reallocation` fails (`Tracked::copies == 0`). On macOS (libc++), `deque`'s move is `noexcept` and everything passes |

The last row is why the claims below say where they were verified.

## Build and run

From the repo root (see the [root README](../../../README.md)):

```bash
cmake -S . -B build
cmake --build build -j
ctest --test-dir build --output-on-failure -L mes2-semana1   # the 4 tests
./build/mes2/semana1-templates/dia1-5/demo_dia1_function_templates
./build/mes2/semana1-templates/dia1-5/demo_dia2_class_templates
./build/mes2/semana1-templates/dia1-5/demo_dia3_constexpr_auto
./build/mes2/semana1-templates/dia1-5/demo_stack
```

Sanitizers:

```bash
cmake -S . -B build-asan -DENABLE_SANITIZERS=ON
cmake --build build-asan -j
ctest --test-dir build-asan --output-on-failure -L mes2-semana1
```

## Day 5 — Self-review

Verified on macOS (Apple Clang, libc++) and on Linux (Ubuntu 24.04,
GCC 13.3, libstdc++, valgrind 3.22):

- [x] Compiles with no warnings with `-Wall -Wextra -Wpedantic -Wshadow
      -Wconversion` and with `-Werror`, on both.
- [x] `ctest` green on both, in the normal build and with ASan + UBSan.
- [x] On Linux, the four test executables are clean under `valgrind
      --leak-check=full`.
- [x] `[[nodiscard]]` on `top()`, `empty()`, `size()`, `==`, `!=`;
      `noexcept` on what can't throw; moves `noexcept`
      (`static_assert`).
- [x] The Day 1 deduction table and the `auto` rules from Day 3 are
      `static_assert`s in `test_deduccion.cpp`, so both compilers check
      them on every build; the rest of the examples run in the demos.
