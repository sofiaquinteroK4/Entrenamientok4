#include "Stack.hpp"
#include "check.hpp"

#include <memory>
#include <string>
#include <type_traits>
#include <utility>

// Test: the same template with different element types. Each type
// stresses a different part of the template: a non-trivial type that
// owns heap memory, a user type with no operator==, bool (the
// std::vector<bool> special case), a move-only type, and a Stack of
// Stacks.

void works_with_std_string() {
    // Long enough to not fit in the small-string buffer, so each string
    // really owns heap memory (ASan would catch a bad copy or free).
    const std::string first(40, 'a');
    std::string second(40, 'b'); // non-const: it *could* be moved from
    Stack<std::string> stack;

    stack.push(first);
    stack.push(second);
    stack.top() += "!";

    CHECK(stack.top() == second + "!");
    CHECK(second == std::string(40, 'b')); // an lvalue is copied, not moved from
    stack.pop();
    CHECK(stack.top() == first);
}

struct Point {
    int x;
    int y;
    // No operator== on purpose (see below).
};

void works_with_a_type_without_equality() {
    // Stack's operator== is only instantiated if it's used. Stack<Point>
    // compiles even though `Point == Point` doesn't exist; `a == b` on
    // two Stack<Point> would be the compile error.
    Stack<Point> stack;

    stack.push(Point{1, 2});
    stack.push({3, 4}); // braces: the parameter type T = Point is known

    CHECK(stack.top().x == 3 && stack.top().y == 4);
    stack.top().x = 30;
    CHECK(stack.top().x == 30);
}

void works_with_bool() {
    // std::vector<bool> packs bits and returns a proxy object, not a
    // bool&. top() returns Stack<bool>::reference (that proxy), which
    // still converts to bool and can be assigned through.
    static_assert(!std::is_same_v<Stack<bool>::reference, bool&>);
    static_assert(std::is_same_v<Stack<int>::reference, int&>);
    Stack<bool> stack;

    stack.push(true);
    stack.push(false);
    stack.top() = true; // assigns through the proxy

    CHECK(stack.top() == true);
    stack.pop();
    CHECK(stack.top() == true);
    CHECK(stack.size() == 1);
}

void works_with_a_move_only_type() {
    Stack<std::unique_ptr<int>> stack;
    auto owner = std::make_unique<int>(42);
    int* raw = owner.get();

    stack.push(std::move(owner)); // push(T&&); push(owner) wouldn't compile
    stack.push(std::make_unique<int>(7)); // a temporary is an rvalue too

    CHECK(owner == nullptr); // ownership moved into the stack
    CHECK(*stack.top() == 7);
    stack.pop(); // frees the 7 (ASan/leak checkers would flag a leak)
    CHECK(stack.top().get() == raw); // the same object, not a copy
    CHECK(*stack.top() == 42);

    // Taking the element back out: move from top(), then pop().
    std::unique_ptr<int> back = std::move(stack.top());
    stack.pop();
    CHECK(*back == 42);
    CHECK(stack.empty());
}

void works_with_a_stack_of_stacks() {
    Stack<Stack<int>> outer;
    Stack<int> inner;
    inner.push(1);
    inner.push(2);

    outer.push(inner);
    outer.top().push(3); // modifies the copy inside `outer`

    CHECK(outer.top().size() == 3);
    CHECK(inner.size() == 2); // the original wasn't touched
}

int main() {
    works_with_std_string();
    works_with_a_type_without_equality();
    works_with_bool();
    works_with_a_move_only_type();
    works_with_a_stack_of_stacks();
    return check::report("Stack<T> with different types");
}
