// Demo: Stack<T> from the stackcalc::stack library, with several
// element types. Same demo as Week 1, now linking to the library
// target instead of a folder-local include path.

#include "stackcalc/Stack.hpp"

#include <iostream>
#include <memory>
#include <stdexcept>
#include <string>

using stackcalc::Stack;

namespace {

// Prints and empties a stack: the elements come out in reverse order of
// insertion (LIFO).
template <typename T>
void drain(const char* label, Stack<T>& stack) {
    std::cout << label << " (size " << stack.size() << "):";
    while (!stack.empty()) {
        std::cout << " " << stack.top();
        stack.pop();
    }
    std::cout << "\n";
}

} // namespace

int main() {
    std::cout << std::boolalpha;
    std::cout << "--- Same template, different types ---\n";
    Stack<int> numbers;
    for (int i = 1; i <= 4; ++i) {
        numbers.push(i);
    }
    drain("  Stack<int>        ", numbers);

    Stack<std::string> words;
    words.push("first");
    words.push("second");
    words.push("third");
    drain("  Stack<std::string>", words);

    Stack<bool> flags;
    flags.push(true);
    flags.push(false);
    drain("  Stack<bool>       ", flags);

    std::cout << "\n--- Move-only type: push(T&&) ---\n";
    Stack<std::unique_ptr<int>> owners;
    owners.push(std::make_unique<int>(42));
    std::cout << "  *owners.top() = " << *owners.top() << "\n";

    std::cout << "\n--- Empty stack ---\n";
    Stack<int> empty;
    try {
        (void)empty.top();
    } catch (const std::out_of_range& e) {
        std::cout << "  caught std::out_of_range: " << e.what() << "\n";
    }
}
