#include "concurrency/BlockingQueue.hpp"
#include "check.hpp"

#include <memory>
#include <stdexcept>
#include <string>

// Test: BlockingQueue's behavior from a single thread (no waiting
// involved). If these fail, the concurrent tests can't be trusted.

using concurrency::BlockingQueue;

void zero_capacity_throws() {
    CHECK_THROWS(BlockingQueue<int>(0), std::invalid_argument);
}

void new_queue_is_empty_and_open() {
    BlockingQueue<int> queue(3);

    CHECK(queue.size() == 0);
    CHECK(queue.capacity() == 3);
    CHECK(!queue.closed());
}

void pop_returns_items_in_fifo_order() {
    BlockingQueue<int> queue(3);
    queue.push(1);
    queue.push(2);
    queue.push(3);

    CHECK(queue.size() == 3);
    CHECK(queue.pop() == 1);
    CHECK(queue.pop() == 2);
    CHECK(queue.pop() == 3);
    CHECK(queue.size() == 0);
}

void close_keeps_the_queued_items() {
    BlockingQueue<std::string> queue(3);
    queue.push("a");
    queue.push("b");

    queue.close();

    CHECK(queue.closed());
    CHECK(queue.pop() == std::string("a")); // still delivered after close
    CHECK(queue.pop() == std::string("b"));
    CHECK(!queue.pop().has_value());        // then: closed and drained
    CHECK(!queue.pop().has_value());        // and stays that way
}

void push_after_close_is_refused() {
    BlockingQueue<int> queue(3);
    queue.close();

    CHECK(!queue.push(7));
    CHECK(queue.size() == 0);
}

void close_twice_is_harmless() {
    BlockingQueue<int> queue(1);
    queue.close();
    queue.close();

    CHECK(queue.closed());
}

void move_only_items_work() {
    BlockingQueue<std::unique_ptr<int>> queue(2);
    queue.push(std::make_unique<int>(5));

    auto item = queue.pop();

    CHECK(item.has_value());
    CHECK(*item != nullptr);
    CHECK(**item == 5);
}

int main() {
    zero_capacity_throws();
    new_queue_is_empty_and_open();
    pop_returns_items_in_fifo_order();
    close_keeps_the_queued_items();
    push_after_close_is_refused();
    close_twice_is_harmless();
    move_only_items_work();
    return check::report("test_basico");
}
