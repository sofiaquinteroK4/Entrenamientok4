#include "Stack.hpp"
#include "check.hpp"

#include <type_traits>
#include <utility>
#include <vector>

// Test: copies and moves, both of the elements (push) and of the whole
// Stack (Rule of 0). `Tracked` counts how many times it is copied or
// moved, so the tests can check that push(T&&) doesn't copy and that
// moving a Stack doesn't touch its elements at all.

struct Tracked {
    static inline int copies = 0;
    static inline int moves = 0;
    static void reset() { copies = moves = 0; }

    int value = 0;

    explicit Tracked(int v) : value(v) {}
    Tracked(const Tracked& other) : value(other.value) { ++copies; }
    Tracked(Tracked&& other) noexcept : value(other.value) { ++moves; }
    Tracked& operator=(const Tracked& other) {
        value = other.value;
        ++copies;
        return *this;
    }
    Tracked& operator=(Tracked&& other) noexcept {
        value = other.value;
        ++moves;
        return *this;
    }
    ~Tracked() = default;
};

// Moves must be noexcept: std::vector<Stack<T>> moves stacks when it
// reallocates only if they are (std::move_if_noexcept). Holds because
// Stack is Rule of 0 over std::vector, whose moves are noexcept.
static_assert(std::is_nothrow_move_constructible_v<Stack<int>>);
static_assert(std::is_nothrow_move_assignable_v<Stack<int>>);

void push_lvalue_copies_once() {
    Stack<Tracked> stack;
    Tracked item(1);
    Tracked::reset();

    stack.push(item);

    CHECK(Tracked::copies == 1);
    CHECK(Tracked::moves == 0);
}

void push_rvalue_moves_and_does_not_copy() {
    Stack<Tracked> stack;
    Tracked item(1);
    Tracked::reset();

    stack.push(std::move(item));
    stack.push(Tracked(2)); // a temporary

    CHECK(Tracked::copies == 0);
    // vector may also move existing elements when it grows (Tracked's
    // move is noexcept), so only "no copies" is guaranteed, plus one
    // move per push.
    CHECK(Tracked::moves >= 2);
}

void copy_is_independent() {
    Stack<int> original;
    original.push(1);
    original.push(2);

    Stack<int> copy(original);
    copy.push(3);
    copy.top() = 30;
    original.pop();

    CHECK(copy.size() == 3 && copy.top() == 30);
    CHECK(original.size() == 1 && original.top() == 1);
}

void copy_assignment_replaces_the_contents() {
    Stack<int> source;
    source.push(7);
    Stack<int> target;
    target.push(1);
    target.push(2);

    target = source;

    CHECK(target == source);
    CHECK(target.size() == 1 && target.top() == 7);
}

void moving_a_stack_does_not_touch_its_elements() {
    Stack<Tracked> source;
    source.push(Tracked(1));
    source.push(Tracked(2));
    const Tracked* top_address = &source.top();
    Tracked::reset();

    Stack<Tracked> moved(std::move(source));

    CHECK(Tracked::copies == 0 && Tracked::moves == 0); // the block is stolen
    CHECK(&moved.top() == top_address);                 // same element, same address
    CHECK(moved.size() == 2 && moved.top().value == 2);
}

void moved_from_stack_is_reusable() {
    Stack<int> source;
    source.push(1);
    Stack<int> target(std::move(source));

    // The standard only promises a "valid but unspecified" moved-from
    // std::vector, so don't assume it's empty: give it a known value
    // first, then use it.
    source = Stack<int>();
    source.push(9);

    CHECK(source.size() == 1 && source.top() == 9);
    CHECK(target.size() == 1 && target.top() == 1);
}

void vector_of_stacks_moves_on_reallocation() {
    std::vector<Stack<Tracked>> stacks;
    stacks.emplace_back();
    stacks.back().push(Tracked(1));
    Tracked::reset();

    for (int i = 0; i < 16; ++i) {
        stacks.emplace_back(); // forces several reallocations
    }

    CHECK(Tracked::copies == 0); // noexcept moves: the Stacks were moved
    CHECK(stacks.front().top().value == 1);
}

int main() {
    push_lvalue_copies_once();
    push_rvalue_moves_and_does_not_copy();
    copy_is_independent();
    copy_assignment_replaces_the_contents();
    moving_a_stack_does_not_touch_its_elements();
    moved_from_stack_is_reusable();
    vector_of_stacks_moves_on_reallocation();
    return check::report("Stack<T> copy and move");
}
