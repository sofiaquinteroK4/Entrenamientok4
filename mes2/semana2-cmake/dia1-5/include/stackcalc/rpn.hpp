#pragma once

// =====================================================================
// Month 2, Week 2: a reverse Polish notation (RPN) calculator.
// =====================================================================
//
// The compiled part of the project. In RPN the operator comes after its
// operands, so no parentheses are needed:
//
//   "3 4 +"        -> 3 + 4         = 7
//   "3 4 + 2 *"    -> (3 + 4) * 2   = 14
//   "5 1 2 + 4 * + 3 -" -> 5 + (1 + 2) * 4 - 3 = 14
//
// It is evaluated with a stack: a number is pushed, an operator pops
// two numbers and pushes the result. That's why it's here: it gives
// Stack<T> a real user, and gives the project a .cpp in src/ to compile
// into a library.
//
// This header is the library's public interface. It only declares;
// the definition is in src/rpn.cpp. It doesn't include Stack.hpp,
// because callers don't need to know a stack is used inside: in CMake,
// the rpn library links to the stack library PRIVATE (see
// src/CMakeLists.txt).

#include <string_view>

namespace stackcalc {

// Evaluates an RPN expression: numbers and the operators + - * /,
// separated by whitespace. A token of only "-" is the operator; "-3"
// is a negative number.
//
// Throws:
// - std::invalid_argument if the expression is empty, has a token that
//   isn't a number or an operator, an operator without two operands, or
//   numbers left over at the end ("1 2" has no operator).
// - std::domain_error on division by zero, or if a result doesn't fit
//   in a double ("1e308 10 *").
[[nodiscard]] double evaluate_rpn(std::string_view expression);

} // namespace stackcalc
