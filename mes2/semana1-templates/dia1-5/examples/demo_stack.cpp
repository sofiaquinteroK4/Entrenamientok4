// Days 4-5: Stack<T> with several element types.
//
// The real checks are in tests/; this demo only shows the stack working
// with the console traces.

#include "Stack.hpp"

#include <iostream>
#include <memory>
#include <stdexcept>
#include <string>

// Prints and empties a stack: the elements come out in reverse order of
// insertion (LIFO). A function template, so it works for any Stack<T>.
template <typename T>
void drain(const char* label, Stack<T>& stack) {
    std::cout << label << " (size " << stack.size() << "):";
    while (!stack.empty()) {
        std::cout << " " << stack.top();
        stack.pop();
    }
    std::cout << "\n";
}

int main() {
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

    Stack<bool> flags; // std::vector<bool> underneath: top() returns a proxy
    flags.push(true);
    flags.push(false);
    std::cout << std::boolalpha;
    drain("  Stack<bool>       ", flags);

    std::cout << "\n--- Move-only type: push(T&&) ---\n";
    Stack<std::unique_ptr<int>> owners;
    auto p = std::make_unique<int>(42);
    owners.push(std::move(p)); // owners.push(p) would not compile: can't copy
    std::cout << "  p after the move: " << (p ? "owns" : "nullptr") << "\n";
    std::cout << "  *owners.top() = " << *owners.top() << "\n";

    std::cout << "\n--- Empty stack ---\n";
    Stack<int> empty;
    try {
        (void)empty.top();
    } catch (const std::out_of_range& e) {
        std::cout << "  caught std::out_of_range: " << e.what() << "\n";
    }
}
