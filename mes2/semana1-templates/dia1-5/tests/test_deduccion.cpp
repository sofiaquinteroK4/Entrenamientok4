#include "check.hpp"

#include <cstddef>
#include <initializer_list>
#include <type_traits>
#include <utility>

// Test: the deduction rules from Days 1-3, checked by the compiler.
//
// Everything here is a static_assert: if a rule written in the README
// were wrong, this file would fail to build, so the rules are checked
// on every compiler the repo is built with. The helpers below only "report" what T was deduced
// as; they're never called, only used inside decltype, so they don't
// need a body.

template <typename T>
struct Deduced {
    using type = T;
};

template <typename T> Deduced<T> by_value(T);        // T
template <typename T> Deduced<T> by_ref(T&);         // T&
template <typename T> Deduced<T> by_const_ref(const T&);
template <typename T> Deduced<T> by_forwarding(T&&); // T&& with a deduced T

template <typename F>
using deduced_t = typename F::type;

int value = 0;
const int const_value = 0;
const int& const_ref = value;
int array[3] = {};

// --- Day 1: by value — drops references and top-level const, decays ---
static_assert(std::is_same_v<deduced_t<decltype(by_value(value))>, int>);
static_assert(std::is_same_v<deduced_t<decltype(by_value(const_value))>, int>);
static_assert(std::is_same_v<deduced_t<decltype(by_value(const_ref))>, int>);
static_assert(std::is_same_v<deduced_t<decltype(by_value(array))>, int*>);
static_assert(std::is_same_v<deduced_t<decltype(by_value("hi"))>, const char*>);

// --- Day 1: by reference — keeps const, arrays don't decay ---
static_assert(std::is_same_v<deduced_t<decltype(by_ref(value))>, int>);
static_assert(std::is_same_v<deduced_t<decltype(by_ref(const_value))>, const int>);
static_assert(std::is_same_v<deduced_t<decltype(by_ref(array))>, int[3]>);
// const T& takes the const itself, so T is plain int.
static_assert(std::is_same_v<deduced_t<decltype(by_const_ref(const_value))>, int>);

// --- Day 1: forwarding reference (T&&) — lvalue -> T&, rvalue -> T ---
static_assert(std::is_same_v<deduced_t<decltype(by_forwarding(value))>, int&>);
static_assert(std::is_same_v<deduced_t<decltype(by_forwarding(const_value))>, const int&>);
static_assert(std::is_same_v<deduced_t<decltype(by_forwarding(42))>, int>);
static_assert(std::is_same_v<deduced_t<decltype(by_forwarding(std::move(value)))>, int>);

// --- Day 2: class templates — every instantiation is a distinct type ---
template <typename T>
struct Box {
    T item;
    static inline int counter = 0;
};
static_assert(!std::is_same_v<Box<int>, Box<long>>);
// C++17 CTAD (aggregates need a deduction guide in C++17)
template <typename T> Box(T) -> Box<T>;
static_assert(std::is_same_v<decltype(Box{2.5}), Box<double>>);

// --- Day 3: auto follows the same rules as by_value / by_ref ---
auto auto_copy = const_ref; // like by_value: int
auto& auto_ref = const_value; // like by_ref: const int&
auto auto_array = array; // decays: int*
auto auto_braces = {1, 2, 3}; // special case: std::initializer_list<int>
static_assert(std::is_same_v<decltype(auto_copy), int>);
static_assert(std::is_same_v<decltype(auto_ref), const int&>);
static_assert(std::is_same_v<decltype(auto_array), int*>);
static_assert(std::is_same_v<decltype(auto_braces), std::initializer_list<int>>);

// --- Day 3: constexpr evaluated by the compiler ---
template <typename T, std::size_t N>
constexpr std::size_t array_size(const T (&)[N]) noexcept {
    return N;
}
static_assert(array_size(array) == 3);

constexpr int sum_to(int n) {
    int total = 0;
    for (int i = 1; i <= n; ++i) {
        total += i;
    }
    return total;
}
static_assert(sum_to(4) == 10);

void counters_are_per_instantiation() {
    Box<int>::counter = 3;

    CHECK(Box<int>::counter == 3);
    CHECK(Box<double>::counter == 0); // a different class, a different static
}

void constexpr_also_runs_at_run_time() {
    int n = 4; // not a constant expression

    CHECK(sum_to(n) == 10);
}

int main() {
    counters_are_per_instantiation();
    constexpr_also_runs_at_run_time();
    (void)auto_copy;
    (void)auto_ref;
    (void)auto_array;
    (void)auto_braces;
    return check::report("Template deduction rules (Days 1-3)");
}
