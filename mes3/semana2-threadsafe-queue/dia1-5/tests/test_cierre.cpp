#include "concurrency/ThreadSafeQueue.hpp"
#include "check.hpp"

#include <atomic>
#include <chrono>
#include <optional>
#include <thread>
#include <vector>

// Test: blocking and shutdown (Days 3 and 5). Each case starts threads
// that should block, gives them time to reach the wait, checks they're
// still blocked, then does whatever must release them.
//
// About the sleeps (same caveat as Week 1's test_bloqueo): "still
// blocked after 50 ms" can't prove a thread would block forever, so these
// tests can't fail when the queue is correct; they can (rarely) miss a
// bug. If close() fails to wake someone, the test hangs and CTest's
// TIMEOUT turns that into a failure.

using concurrency::ThreadSafeQueue;
using namespace std::chrono_literals;

constexpr auto kSettle = 50ms;

void pop_waits_for_a_push() {
    ThreadSafeQueue<int> queue;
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

void push_never_blocks() {
    // Unbounded: many pushes with no consumer must all return true.
    ThreadSafeQueue<int> queue;

    bool all_pushed = true;
    for (int i = 0; i < 100000; ++i) all_pushed = queue.push(i) && all_pushed;

    CHECK(all_pushed);
    CHECK(queue.size() == 100000);
}

void close_wakes_every_blocked_consumer() {
    // The notify_all case: with notify_one in close(), 3 of these 4
    // would sleep forever (and the test would hit the TIMEOUT).
    ThreadSafeQueue<int> queue;
    // Threads count into atomics and main CHECKs after join():
    // check::failures is a plain int, not safe to touch from threads.
    std::atomic<int> finished{0};
    std::atomic<int> got_an_item{0};
    std::vector<std::thread> consumers;
    for (int c = 0; c < 4; ++c) {
        consumers.emplace_back([&] {
            if (queue.pop().has_value()) ++got_an_item;
            ++finished;
        });
    }
    std::this_thread::sleep_for(kSettle);
    CHECK(finished == 0);

    queue.close();
    for (auto& t : consumers) t.join();

    CHECK(finished == 4);
    CHECK(got_an_item == 0); // woken by close, not by an item
}

void blocked_consumers_drain_before_stopping() {
    // Consumers already waiting; 3 items arrive, then close. All 3 items
    // must be delivered, and then every consumer must stop.
    ThreadSafeQueue<int> queue;
    std::atomic<int> delivered{0};
    std::vector<std::thread> consumers;
    for (int c = 0; c < 2; ++c) {
        consumers.emplace_back([&] {
            while (queue.pop()) ++delivered;
        });
    }
    std::this_thread::sleep_for(kSettle);

    queue.push(1);
    queue.push(2);
    queue.push(3);
    queue.close();
    for (auto& t : consumers) t.join();

    CHECK(delivered == 3);
    CHECK(queue.empty());
}

void close_from_another_thread_while_waiting() {
    // A stop request from a thread that isn't main (e.g. a signal
    // handler thread or a supervisor).
    ThreadSafeQueue<int> queue;
    std::atomic<bool> returned{false};

    std::thread consumer([&] {
        while (queue.pop()) {
        }
        returned = true;
    });
    std::thread closer([&] {
        std::this_thread::sleep_for(kSettle);
        queue.close();
    });

    closer.join();
    consumer.join();

    CHECK(returned);
}

void close_races_with_consumers_starting() {
    // No sleeps: close() may run before, during, or after each consumer
    // reaches wait(). Whatever the interleaving, nobody may stay blocked
    // (the lost-wakeup case the README explains). Repeated to try many
    // interleavings; a hang hits the TIMEOUT.
    for (int round = 0; round < 500; ++round) {
        ThreadSafeQueue<int> queue;
        std::vector<std::thread> consumers;
        for (int c = 0; c < 3; ++c) {
            consumers.emplace_back([&queue] {
                while (queue.pop()) {
                }
            });
        }
        queue.close();
        for (auto& t : consumers) t.join();
    }
    CHECK(true); // reaching here is the check
}

int main() {
    pop_waits_for_a_push();
    push_never_blocks();
    close_wakes_every_blocked_consumer();
    blocked_consumers_drain_before_stopping();
    close_from_another_thread_while_waiting();
    close_races_with_consumers_starting();
    return check::report("tsqueue_cierre");
}
