// Day 3: constexpr and auto — and when they add real value.
//
// The theory is in the README; this demo shows each case running.

#include <array>
#include <cstddef>
#include <initializer_list>
#include <iostream>
#include <map>
#include <memory>
#include <string>
#include <type_traits>
#include <vector>

// --- constexpr functions --------------------------------------------
// Can run at compile time when the arguments are constants, and at run
// time otherwise. Same code, two uses.
constexpr unsigned long long factorial(unsigned n) {
    unsigned long long result = 1;
    for (unsigned i = 2; i <= n; ++i) {
        result *= i;
    }
    return result;
}

// Checked by the compiler: if factorial() had a bug, the build fails.
static_assert(factorial(0) == 1);
static_assert(factorial(5) == 120);

// A lookup table computed at compile time, with no run-time cost and no
// hand-typed magic numbers.
constexpr std::array<int, 8> make_squares() {
    std::array<int, 8> table{};
    for (std::size_t i = 0; i < table.size(); ++i) {
        table[i] = static_cast<int>(i * i);
    }
    return table;
}
constexpr auto squares = make_squares();
static_assert(squares[7] == 49);

// --- if constexpr (C++17) -------------------------------------------
// Chooses a branch at compile time; the other branch is discarded and
// not even instantiated. Without `constexpr`, `value.size()` would fail
// to compile for T = int.
template <typename T>
std::string describe(const T& value) {
    if constexpr (std::is_arithmetic_v<T>) {
        return "number " + std::to_string(value);
    } else {
        return "container with " + std::to_string(value.size()) + " element(s)";
    }
}

int main() {
    std::cout << std::boolalpha;
    std::cout << "--- constexpr ---\n";
    std::cout << "  factorial(10) at compile time = "
              << std::integral_constant<unsigned long long, factorial(10)>::value << "\n";
    unsigned n = 12; // not a constant: same function, run at run time
    std::cout << "  factorial(" << n << ") at run time   = " << factorial(n) << "\n";
    std::cout << "  squares[5] (compile-time table) = " << squares[5] << "\n";

    std::cout << "\n--- if constexpr ---\n";
    std::cout << "  describe(42)          -> " << describe(42) << "\n";
    std::cout << "  describe(vector of 3) -> " << describe(std::vector<int>{1, 2, 3}) << "\n";

    std::cout << "\n--- auto where it helps ---\n";
    std::map<std::string, std::vector<int>> scores{{"ana", {9, 7}}, {"luis", {8}}};
    // Without auto: std::map<std::string, std::vector<int>>::const_iterator
    auto it = scores.find("ana");
    std::cout << "  scores.find(\"ana\") -> " << it->second.size() << " score(s)\n";
    // The type is already written on the right: no need to repeat it.
    auto owner = std::make_unique<std::string>("unique");
    std::cout << "  make_unique<std::string> -> " << *owner << "\n";
    // A lambda's type has no name: auto is the only way to store it.
    auto twice = [](int x) { return 2 * x; };
    std::cout << "  twice(21) -> " << twice(21) << "\n";
    // Structured bindings (C++17) always use auto.
    for (const auto& [name, list] : scores) {
        std::cout << "  " << name << ": " << list.size() << " score(s)\n";
    }

    std::cout << "\n--- auto pitfalls (same rules as template deduction) ---\n";
    std::vector<std::string> names{"ana", "luis"};
    auto copy = names[0];  // auto drops the reference: this is a COPY
    auto& ref = names[0];  // auto& keeps it: this refers to the element
    copy += " (copy)";
    ref += " (ref)";
    std::cout << "  names[0] after editing copy and ref: " << names[0] << "\n";

    const int limit = 10;
    auto not_const = limit; // top-level const is dropped too: int, not const int
    not_const += 1;
    std::cout << "  auto from const int is const? " << std::is_const_v<decltype(not_const)>
              << " (value " << not_const << ")\n";

    auto braces = {1, 2, 3}; // std::initializer_list<int>, not a container
    std::cout << "  auto x = {1, 2, 3} is initializer_list<int>? "
              << std::is_same_v<decltype(braces), std::initializer_list<int>> << "\n";
}
