// Tests for stackcalc::evaluate_rpn (the compiled library in src/).
//
// The valid cases are a parameterized test (TEST_P): one test body, run
// once per row of the table, and each row shows up in ctest as its own
// test with the expression in its name.

#include "stackcalc/rpn.hpp"

#include <gtest/gtest.h>

#include <ostream>
#include <stdexcept>
#include <string>

using stackcalc::evaluate_rpn;

namespace {

struct RpnCase {
    const char* expression;
    double expected;
};

// So a failing row prints its expression instead of raw bytes. CMake's
// gtest_discover_tests() also uses this text in the CTest test name, so
// tabs and newlines are escaped: a raw '\n' breaks the discovery, and
// that row silently disappears from ctest (it happened here).
void PrintTo(const RpnCase& c, std::ostream* os) {
    *os << '"';
    for (const char* p = c.expression; *p != '\0'; ++p) {
        switch (*p) {
        case '\t':
            *os << "\\t";
            break;
        case '\n':
            *os << "\\n";
            break;
        default:
            *os << *p;
        }
    }
    *os << '"';
}

class RpnValidTest : public ::testing::TestWithParam<RpnCase> {};

TEST_P(RpnValidTest, Evaluates) {
    const RpnCase& c = GetParam();

    EXPECT_DOUBLE_EQ(evaluate_rpn(c.expression), c.expected);
}

INSTANTIATE_TEST_SUITE_P(Expressions, RpnValidTest, ::testing::Values(
    RpnCase{"42", 42.0},                     // a single number
    RpnCase{"3 4 +", 7.0},
    RpnCase{"3 4 + 2 *", 14.0},              // (3 + 4) * 2
    RpnCase{"3 4 2 * +", 11.0},              // 3 + 4 * 2
    RpnCase{"5 1 2 + 4 * + 3 -", 14.0},
    RpnCase{"10 4 -", 6.0},                  // order: 10 - 4, not 4 - 10
    RpnCase{"8 2 /", 4.0},                   // order: 8 / 2, not 2 / 8
    RpnCase{"1 3 /", 1.0 / 3.0},             // not integer division
    RpnCase{"-3 2 *", -6.0},                 // "-3" is a number
    RpnCase{"2.5 1e1 *", 25.0},              // decimals, scientific notation
    RpnCase{"  1\t2\n+  ", 3.0}));           // any whitespace separates

TEST(RpnErrorTest, EmptyOrBlankExpression) {
    EXPECT_THROW((void)evaluate_rpn(""), std::invalid_argument);
    EXPECT_THROW((void)evaluate_rpn(" \t\n"), std::invalid_argument);
}

TEST(RpnErrorTest, OperatorWithoutTwoOperands) {
    EXPECT_THROW((void)evaluate_rpn("+"), std::invalid_argument);
    EXPECT_THROW((void)evaluate_rpn("1 +"), std::invalid_argument);
    EXPECT_THROW((void)evaluate_rpn("1 2 + *"), std::invalid_argument);
}

TEST(RpnErrorTest, ValuesLeftOver) {
    EXPECT_THROW((void)evaluate_rpn("1 2"), std::invalid_argument);
    EXPECT_THROW((void)evaluate_rpn("1 2 3 +"), std::invalid_argument);
}

TEST(RpnErrorTest, TokenThatIsNotANumber) {
    EXPECT_THROW((void)evaluate_rpn("2 x *"), std::invalid_argument);
    EXPECT_THROW((void)evaluate_rpn("3x"), std::invalid_argument); // strtod would stop at 'x'
    EXPECT_THROW((void)evaluate_rpn("1 2 %"), std::invalid_argument);
    EXPECT_THROW((void)evaluate_rpn("1 2 ++"), std::invalid_argument);
}

TEST(RpnErrorTest, NonFiniteNumbersAreRejected) {
    EXPECT_THROW((void)evaluate_rpn("inf"), std::invalid_argument);
    EXPECT_THROW((void)evaluate_rpn("nan"), std::invalid_argument);
    EXPECT_THROW((void)evaluate_rpn("1e999"), std::invalid_argument); // overflows
}

// Checks the message too: 1 / 0 is inf, so without its own check the
// division would still throw std::domain_error, from the "result out of
// range" check. The type alone would pass for the wrong reason.
void expect_division_by_zero(const char* expression) {
    try {
        (void)evaluate_rpn(expression);
        ADD_FAILURE() << expression << ": expected std::domain_error";
    } catch (const std::domain_error& e) {
        EXPECT_NE(std::string(e.what()).find("division by zero"), std::string::npos)
            << expression << ": " << e.what();
    }
}

TEST(RpnErrorTest, DivisionByZero) {
    expect_division_by_zero("1 0 /");
    expect_division_by_zero("1 2 2 - /");
    expect_division_by_zero("0 0 /"); // NaN, not inf
}

TEST(RpnErrorTest, ResultOutOfRange) {
    EXPECT_THROW((void)evaluate_rpn("1e308 10 *"), std::domain_error);
}

TEST(RpnErrorTest, MessageNamesTheBadToken) {
    try {
        (void)evaluate_rpn("1 abc +");
        FAIL() << "expected std::invalid_argument";
    } catch (const std::invalid_argument& e) {
        EXPECT_NE(std::string(e.what()).find("'abc'"), std::string::npos) << e.what();
    }
}

} // namespace
