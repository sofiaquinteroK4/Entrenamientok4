#include "stackcalc/rpn.hpp"

#include "stackcalc/Stack.hpp"

#include <cerrno>
#include <cmath>     // std::isfinite
#include <cstdlib>   // std::strtod
#include <sstream>
#include <stdexcept>
#include <string>

namespace stackcalc {

// Helpers with internal linkage: nothing outside this .cpp can see or
// call them, so they're not part of the library's interface.
namespace {

bool is_operator(const std::string& token) {
    return token.size() == 1 && std::string("+-*/").find(token[0]) != std::string::npos;
}

// The whole token must be a finite number: "3x" is rejected (strtod
// would stop at the 'x'), and so are "inf", "nan" and "1e999".
double parse_number(const std::string& token) {
    errno = 0;
    char* end = nullptr;
    const double value = std::strtod(token.c_str(), &end);
    if (end != token.c_str() + token.size() || errno == ERANGE || !std::isfinite(value)) {
        throw std::invalid_argument("rpn: '" + token + "' is not a number or an operator");
    }
    return value;
}

double apply(char op, double lhs, double rhs) {
    switch (op) {
    case '+':
        return lhs + rhs;
    case '-':
        return lhs - rhs;
    case '*':
        return lhs * rhs;
    default: // '/', the only other token is_operator() accepts
        if (rhs == 0.0) {
            throw std::domain_error("rpn: division by zero");
        }
        return lhs / rhs;
    }
}

// Reads the top and removes it: Stack::pop() returns void on purpose
// (see Stack.hpp), so the two steps go together here.
double pop_value(Stack<double>& operands) {
    const double value = operands.top();
    operands.pop();
    return value;
}

} // namespace

double evaluate_rpn(std::string_view expression) {
    Stack<double> operands;
    std::istringstream tokens{std::string(expression)};
    std::string token;

    while (tokens >> token) {
        if (!is_operator(token)) {
            operands.push(parse_number(token));
            continue;
        }
        if (operands.size() < 2) {
            throw std::invalid_argument("rpn: '" + token + "' needs two operands");
        }
        // The right operand is on top: "8 2 /" is 8 / 2, not 2 / 8.
        const double rhs = pop_value(operands);
        const double lhs = pop_value(operands);
        const double result = apply(token[0], lhs, rhs);
        if (!std::isfinite(result)) { // e.g. "1e308 10 *" overflows to inf
            throw std::domain_error("rpn: result out of range");
        }
        operands.push(result);
    }

    if (operands.empty()) {
        throw std::invalid_argument("rpn: empty expression");
    }
    if (operands.size() > 1) {
        throw std::invalid_argument("rpn: " + std::to_string(operands.size()) +
                                    " values left, missing an operator");
    }
    return operands.top();
}

} // namespace stackcalc
