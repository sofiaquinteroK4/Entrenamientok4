#include "concurrency/ThreadSafeQueue.hpp"
#include "check.hpp"

#include <memory>
#include <optional>
#include <string>
#include <type_traits>

// Test: the interface from a single thread (Days 2-3, plus close() from
// Day 5). Each function covers one behavior, arrange-act-assert.

using concurrency::ThreadSafeQueue;

// Shared by reference only (Day 2 decision).
static_assert(!std::is_copy_constructible_v<ThreadSafeQueue<int>>);
static_assert(!std::is_copy_assignable_v<ThreadSafeQueue<int>>);
static_assert(!std::is_move_constructible_v<ThreadSafeQueue<int>>);

void new_queue_is_empty() {
    ThreadSafeQueue<int> queue;

    CHECK(queue.empty());
    CHECK(queue.size() == 0);
    CHECK(!queue.closed());
}

void fifo_order() {
    ThreadSafeQueue<int> queue;

    for (int i = 1; i <= 5; ++i) CHECK(queue.push(i));

    CHECK(queue.size() == 5);
    for (int i = 1; i <= 5; ++i) CHECK(queue.pop() == i);
    CHECK(queue.empty());
}

void try_pop_on_empty_returns_nullopt() {
    ThreadSafeQueue<int> queue;

    const auto item = queue.try_pop(); // must not block

    CHECK(!item.has_value());
}

void try_pop_takes_the_oldest() {
    ThreadSafeQueue<std::string> queue;
    queue.push("a");
    queue.push("b");

    const auto first = queue.try_pop();

    CHECK(first == std::string("a"));
    CHECK(queue.size() == 1);
}

void pop_and_try_pop_share_the_order() {
    ThreadSafeQueue<int> queue;
    queue.push(1);
    queue.push(2);
    queue.push(3);

    CHECK(queue.try_pop() == 1);
    CHECK(queue.pop() == 2);
    CHECK(queue.try_pop() == 3);
    CHECK(!queue.try_pop());
}

void move_only_type() {
    // push(T) moves, pop() moves out: unique_ptr must work.
    ThreadSafeQueue<std::unique_ptr<int>> queue;
    queue.push(std::make_unique<int>(42));

    auto item = queue.pop();

    CHECK(item.has_value());
    CHECK(*item != nullptr);
    CHECK(**item == 42);
}

void close_keeps_queued_items() {
    ThreadSafeQueue<int> queue;
    queue.push(1);
    queue.push(2);

    queue.close();

    CHECK(queue.closed());
    CHECK(queue.pop() == 1);
    CHECK(queue.try_pop() == 2);
    CHECK(!queue.pop());     // closed and empty: returns at once
    CHECK(!queue.try_pop());
}

void push_after_close_is_refused() {
    ThreadSafeQueue<int> queue;
    queue.close();

    const bool pushed = queue.push(1);

    CHECK(!pushed);
    CHECK(queue.empty());
}

void close_twice_is_harmless() {
    ThreadSafeQueue<int> queue;
    queue.push(1);

    queue.close();
    queue.close();

    CHECK(queue.closed());
    CHECK(queue.pop() == 1);
    CHECK(!queue.pop());
}

int main() {
    new_queue_is_empty();
    fifo_order();
    try_pop_on_empty_returns_nullopt();
    try_pop_takes_the_oldest();
    pop_and_try_pop_share_the_order();
    move_only_type();
    close_keeps_queued_items();
    push_after_close_is_refused();
    close_twice_is_harmless();
    return check::report("tsqueue_basico");
}
