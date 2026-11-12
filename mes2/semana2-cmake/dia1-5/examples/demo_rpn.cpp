// Demo: the RPN calculator from the stackcalc::rpn library.
//
// With no arguments, evaluates a few sample expressions. With
// arguments, evaluates each one:
//
//   ./stackcalc_demo_rpn "3 4 + 2 *" "1 0 /"

#include "stackcalc/rpn.hpp"

#include <iostream>
#include <stdexcept>

namespace {

// Returns false if the expression was rejected.
bool show(const char* expression) {
    try {
        // Evaluate before printing anything, so an error doesn't leave a
        // half-written "expression = " line behind.
        const double result = stackcalc::evaluate_rpn(expression);
        std::cout << "  \"" << expression << "\"  =  " << result << "\n";
        return true;
    } catch (const std::exception& e) { // invalid_argument or domain_error
        std::cout << "  \"" << expression << "\"  ->  error: " << e.what() << "\n";
        return false;
    }
}

} // namespace

int main(int argc, char* argv[]) {
    if (argc > 1) {
        bool all_ok = true;
        for (int i = 1; i < argc; ++i) {
            all_ok = show(argv[i]) && all_ok;
        }
        return all_ok ? 0 : 1;
    }

    std::cout << "--- Valid expressions ---\n";
    show("3 4 +");
    show("3 4 + 2 *");
    show("5 1 2 + 4 * + 3 -");
    show("8 2 /");
    show("-3 2.5 *");

    std::cout << "\n--- Rejected expressions ---\n";
    show("");
    show("1 +");
    show("1 2");
    show("2 x *");
    show("1 0 /");
    return 0;
}
