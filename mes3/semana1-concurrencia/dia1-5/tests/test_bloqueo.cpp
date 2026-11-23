#include "concurrency/BlockingQueue.hpp"
#include "check.hpp"

#include <atomic>
#include <chrono>
#include <optional>
#include <thread>

// Test: the blocking behavior. Each case starts a thread that should
// block, gives it time to reach the wait, checks it's still blocked,
// then does whatever must release it.
//
// About the sleeps: "still blocked after 50 ms" can't prove it would
// block forever, and on a very slow machine the thread might not even
// have reached the wait yet. So these tests can't fail when the queue
// is correct; they can (rarely) miss a bug. The FAIL direction is
// reliable: if the thread finishes early, the queue didn't block.

using concurrency::BlockingQueue;
using namespace std::chrono_literals;

constexpr auto kSettle = 50ms;

void pop_waits_for_a_push() {
    BlockingQueue<int> queue(2);
    std::atomic<bool> returned{false};
    std::optional<int> got;

    std::thread consumer([&] {
        got = queue.pop();
        returned = true;
    });
    std::this_thread::sleep_for(kSettle);
    CHECK(!returned); // empty queue: still waiting

    queue.push(9);
    consumer.join();

    CHECK(returned);
    CHECK(got == 9);
}

void push_waits_while_full() {
    BlockingQueue<int> queue(1);
    queue.push(1); // full now
    std::atomic<bool> returned{false};

    std::thread producer([&] {
        queue.push(2);
        returned = true;
    });
    std::this_thread::sleep_for(kSettle);
    CHECK(!returned); // no room: still waiting

    CHECK(queue.pop() == 1); // makes room
    producer.join();

    CHECK(returned);
    CHECK(queue.pop() == 2);
}

void close_wakes_a_waiting_consumer() {
    BlockingQueue<int> queue(1);
    std::atomic<bool> returned{false};
    std::optional<int> got = 123;

    std::thread consumer([&] {
        got = queue.pop();
        returned = true;
    });
    std::this_thread::sleep_for(kSettle);
    CHECK(!returned);

    queue.close();
    consumer.join();

    CHECK(!got.has_value()); // woke up with "closed", not with an item
}

void close_wakes_a_waiting_producer() {
    BlockingQueue<int> queue(1);
    queue.push(1);
    std::atomic<bool> returned{false};
    bool pushed = true;

    std::thread producer([&] {
        pushed = queue.push(2);
        returned = true;
    });
    std::this_thread::sleep_for(kSettle);
    CHECK(!returned);

    queue.close();
    producer.join();

    CHECK(!pushed);          // gave up: the queue closed while it waited
    CHECK(queue.pop() == 1); // the item already inside is still there
}

void close_wakes_every_waiting_consumer() {
    // This is the notify_all in close(): with notify_one, only one of
    // the four would wake up and join() would hang.
    BlockingQueue<int> queue(1);
    std::atomic<int> finished{0};
    std::thread consumers[4];
    for (auto& t : consumers) {
        t = std::thread([&] {
            while (queue.pop()) {
            }
            ++finished;
        });
    }
    std::this_thread::sleep_for(kSettle);
    CHECK(finished == 0);

    queue.close();
    for (auto& t : consumers) t.join();

    CHECK(finished == 4);
}

int main() {
    pop_waits_for_a_push();
    push_waits_while_full();
    close_wakes_a_waiting_consumer();
    close_wakes_a_waiting_producer();
    close_wakes_every_waiting_consumer();
    return check::report("test_bloqueo");
}
