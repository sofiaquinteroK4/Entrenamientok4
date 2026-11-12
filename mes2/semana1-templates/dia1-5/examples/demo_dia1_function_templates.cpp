// Day 1: function templates — syntax and type deduction.
//
// A function template is a recipe, not a function: the compiler writes
// (instantiates) a real function for each set of template arguments it
// is used with. The theory is in the README; this demo shows each rule
// running.

#include <cstddef>
#include <iostream>
#include <string>

// --- Syntax ---------------------------------------------------------
// `typename T` declares a type parameter (`class T` means the same).
// T must support `<`: that's the template's implicit requirement. If it
// doesn't, the error only appears when someone instantiates it.
template <typename T>
const T& max_of(const T& a, const T& b) {
    return (a < b) ? b : a;
}

// Two independent type parameters: lets max_of mix types. The return
// type can't be T or U, so it's deduced with `auto` (Day 3).
template <typename T, typename U>
auto max_mixed(const T& a, const U& b) {
    return (a < b) ? b : a; // common type of T and U (int, double -> double)
}

// A template parameter that only appears in the return type can't be
// deduced from the arguments: the caller must write it.
template <typename To, typename From>
To convert(const From& value) {
    return static_cast<To>(value);
}

// A non-type template parameter: N is a compile-time value, and here it
// is deduced from the array's type (int[4] -> T = int, N = 4).
template <typename T, std::size_t N>
constexpr std::size_t array_size(const T (&)[N]) noexcept {
    return N;
}

// A non-template overload. For an exact match, the compiler prefers it
// over the template.
const char* describe(int) { return "non-template describe(int)"; }

template <typename T>
const char* describe(T) { return "template describe<T>"; }

int main() {
    std::cout << "--- Deduction from the arguments ---\n";
    std::cout << "  max_of(3, 7)          = " << max_of(3, 7) << "   (T = int)\n";
    std::cout << "  max_of(2.5, 1.5)      = " << max_of(2.5, 1.5) << " (T = double)\n";
    std::string a = "apple", b = "pear";
    std::cout << "  max_of(apple, pear)   = " << max_of(a, b) << "  (T = std::string)\n";

    std::cout << "\n--- No implicit conversions while deducing ---\n";
    // max_of(1, 2.5);   // error: T deduced as int from 1 and as double
    //                   // from 2.5 — conflict, no conversion is tried.
    std::cout << "  max_of<double>(1, 2.5) = " << max_of<double>(1, 2.5)
              << " (T given explicitly, then 1 converts)\n";
    std::cout << "  max_mixed(1, 2.5)      = " << max_mixed(1, 2.5)
              << " (two parameters, T = int, U = double)\n";

    std::cout << "\n--- Parameters that can't be deduced ---\n";
    // convert(3.9);     // error: nothing tells the compiler what To is
    std::cout << "  convert<int>(3.9)      = " << convert<int>(3.9)
              << "   (To given, From = double deduced)\n";

    std::cout << "\n--- Non-type parameter deduced from an array ---\n";
    int numbers[] = {4, 8, 15, 16};
    std::cout << "  array_size(numbers)    = " << array_size(numbers) << "\n";

    std::cout << "\n--- Overload resolution: template vs non-template ---\n";
    std::cout << "  describe(42)   -> " << describe(42) << "\n";
    std::cout << "  describe(42L)  -> " << describe(42L) << " (exact match for T = long)\n";
    std::cout << "  describe<>(42) -> " << describe<>(42) << " (<> forces the template)\n";
}
