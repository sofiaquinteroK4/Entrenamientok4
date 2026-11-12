// Day 2: class templates, and how they differ from function templates.
//
// The theory is in the README; this demo shows each difference running.

#include <cstddef>
#include <iostream>
#include <string>
#include <type_traits>
#include <utility>

// --- Syntax ---------------------------------------------------------
// The template parameter list goes before the class. Inside the class,
// `Box` alone means `Box<T>` (the "injected class name").
template <typename T>
class Box {
public:
    explicit Box(T value) : value_(std::move(value)) {}

    [[nodiscard]] const T& get() const noexcept { return value_; }

    // Only instantiated if someone calls it. Box<T> of a type without
    // operator+ still compiles, as long as nobody calls doubled().
    [[nodiscard]] T doubled() const { return value_ + value_; }

    // A static member: there is one per instantiation, not one for all
    // Boxes. Box<int>::created and Box<double>::created are unrelated.
    static inline int created = 0;

private:
    T value_;
};

// Default template arguments and a non-type parameter, like std::array.
template <typename T = int, std::size_t N = 3>
struct FixedArray {
    T items[N];
    static constexpr std::size_t size() noexcept { return N; }
};

// Specialization: a different implementation for one specific type.
// Classes allow full and partial specialization; functions only allow
// full specialization (overloading is used instead).
template <typename T>
struct TypeName {
    static constexpr const char* value = "something else";
};

template <>
struct TypeName<int> { // full specialization
    static constexpr const char* value = "int";
};

template <typename T>
struct TypeName<T*> { // partial specialization: any pointer
    static constexpr const char* value = "a pointer";
};

struct NoPlus {}; // has no operator+

int main() {
    std::cout << std::boolalpha;
    std::cout << "--- Template arguments ---\n";
    Box<int> explicit_box(21); // written explicitly (the only way before C++17)
    Box deduced_box(2.5);      // C++17 CTAD: deduced from the constructor -> Box<double>
    std::cout << "  Box<int>(21).doubled() = " << explicit_box.doubled() << "\n";
    std::cout << "  Box(2.5) is Box<double>? "
              << std::is_same_v<decltype(deduced_box), Box<double>> << "\n";

    std::cout << "\n--- Each instantiation is a distinct type ---\n";
    std::cout << "  Box<int> and Box<long> are the same type? "
              << std::is_same_v<Box<int>, Box<long>> << "\n";
    Box<int>::created = 5;
    std::cout << "  Box<int>::created = " << Box<int>::created
              << ", Box<double>::created = " << Box<double>::created << "\n";

    std::cout << "\n--- Members are instantiated only when used ---\n";
    Box<NoPlus> no_plus{NoPlus{}}; // compiles: doubled() is never called
    (void)no_plus.get();
    // no_plus.doubled();          // error only here: NoPlus has no operator+
    std::cout << "  Box<NoPlus> compiled without operator+\n";

    std::cout << "\n--- Defaults and non-type parameters ---\n";
    FixedArray<> defaults{};            // FixedArray<int, 3>
    FixedArray<char, 8> eight_chars{};
    std::cout << "  FixedArray<>::size()        = " << defaults.size() << "\n";
    std::cout << "  FixedArray<char, 8>::size() = " << eight_chars.size() << "\n";

    std::cout << "\n--- Specialization ---\n";
    std::cout << "  TypeName<int>     = " << TypeName<int>::value << "\n";
    std::cout << "  TypeName<double*> = " << TypeName<double*>::value << "\n";
    std::cout << "  TypeName<char>    = " << TypeName<char>::value << "\n";
}
