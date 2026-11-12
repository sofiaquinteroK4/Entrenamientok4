#include "Stack.hpp"
#include "check.hpp"

#include <stdexcept>

// Test: the basic operations, with T = int. Each function covers one
// behavior and follows arrange-act-assert.

void new_stack_is_empty() {
    Stack<int> stack;

    CHECK(stack.empty());
    CHECK(stack.size() == 0);
}

void push_puts_the_value_on_top() {
    Stack<int> stack;

    stack.push(10);
    stack.push(20);

    CHECK(!stack.empty());
    CHECK(stack.size() == 2);
    CHECK(stack.top() == 20); // the last one pushed
}

void pop_removes_in_lifo_order() {
    Stack<int> stack;
    stack.push(1);
    stack.push(2);
    stack.push(3);

    CHECK(stack.top() == 3);
    stack.pop();
    CHECK(stack.top() == 2);
    stack.pop();
    CHECK(stack.top() == 1);
    stack.pop();

    CHECK(stack.empty());
}

void top_returns_a_reference_to_the_element() {
    Stack<int> stack;
    stack.push(5);

    stack.top() = 50; // modifies the element in place, not a copy

    CHECK(stack.top() == 50);
    CHECK(stack.size() == 1);
}

void top_works_on_a_const_stack() {
    Stack<int> stack;
    stack.push(7);
    const Stack<int>& view = stack;

    CHECK(view.top() == 7); // uses the const overload
}

void top_and_pop_on_empty_throw() {
    Stack<int> stack;
    const Stack<int>& view = stack;

    CHECK_THROWS(stack.top(), std::out_of_range);
    CHECK_THROWS(view.top(), std::out_of_range);
    CHECK_THROWS(stack.pop(), std::out_of_range);
    CHECK(stack.empty()); // a failed pop() doesn't break the stack
}

void stack_is_reusable_after_being_emptied() {
    Stack<int> stack;
    stack.push(1);
    stack.pop();

    stack.push(2);

    CHECK(stack.size() == 1);
    CHECK(stack.top() == 2);
}

void equality_compares_elements_in_order() {
    Stack<int> a;
    Stack<int> b;
    a.push(1);
    a.push(2);
    b.push(1);
    b.push(2);
    Stack<int> reversed;
    reversed.push(2);
    reversed.push(1);
    Stack<int> shorter;
    shorter.push(1);

    CHECK(a == b);
    CHECK(a != reversed); // same elements, different order
    CHECK(a != shorter);  // different size
    CHECK(Stack<int>() == Stack<int>());
}

int main() {
    new_stack_is_empty();
    push_puts_the_value_on_top();
    pop_removes_in_lifo_order();
    top_returns_a_reference_to_the_element();
    top_works_on_a_const_stack();
    top_and_pop_on_empty_throw();
    stack_is_reusable_after_being_emptied();
    equality_compares_elements_in_order();
    return check::report("Stack<int> basic operations");
}
