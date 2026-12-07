// Day 5: clean shutdown with close() — stopping threads without anyone
// staying blocked.
//
//   ./demo_dia5_shutdown [producers] [consumers] [items]
//   (default 4 4 10000; items = per producer)
//
// Four scenarios, each checked; the exit code is 0 only if all pass:
//   1. Consumers blocked on an EMPTY queue: close() wakes all of them.
//   2. close() with items still queued: consumers drain them first.
//   3. push() after close() is refused; try_pop() still drains.
//   4. Day 4's stress run, with close() instead of poison pills.

#include "concurrency/ThreadSafeQueue.hpp"
#include "validation.hpp"

#include <atomic>
#include <chrono>
#include <cstddef>
#include <cstdlib>
#include <iostream>
#include <thread>
#include <vector>

namespace {

using concurrency::ThreadSafeQueue;
using Clock = std::chrono::steady_clock;

const char* verdict(bool ok) { return ok ? "  OK" : "  FAIL"; }

// --- 1. Nobody stays blocked ---------------------------------------------
bool wake_blocked_consumers() {
    std::cout << "1. 4 consumers blocked on an empty queue, then close()\n";
    ThreadSafeQueue<int> queue;
    std::atomic<int> finished{0};
    std::vector<std::thread> consumers;
    for (int c = 0; c < 4; ++c) {
        consumers.emplace_back([&queue, &finished] {
            while (queue.pop()) {
            } // pop() returns nullopt once closed and empty
            ++finished;
        });
    }

    std::this_thread::sleep_for(std::chrono::milliseconds(50)); // let them block
    const int before = finished.load();
    const auto t0 = Clock::now();
    queue.close();
    for (auto& t : consumers) t.join();
    const auto us =
        std::chrono::duration_cast<std::chrono::microseconds>(Clock::now() - t0).count();

    const bool ok = before == 0 && finished.load() == 4;
    std::cout << "   finished before close: " << before << ", after: " << finished.load()
              << " (joined " << us << " us after close)" << verdict(ok) << "\n\n";
    return ok;
}

// --- 2. close() doesn't throw items away ---------------------------------
bool drain_after_close() {
    std::cout << "2. 5 items queued, close(), then 2 consumers start\n";
    ThreadSafeQueue<int> queue;
    for (int i = 1; i <= 5; ++i) queue.push(i);
    queue.close();

    std::atomic<int> sum{0};
    std::atomic<int> count{0};
    std::vector<std::thread> consumers;
    for (int c = 0; c < 2; ++c) {
        consumers.emplace_back([&] {
            while (auto item = queue.pop()) {
                sum += *item;
                ++count;
            }
        });
    }
    for (auto& t : consumers) t.join();

    const bool ok = count.load() == 5 && sum.load() == 15 && queue.empty();
    std::cout << "   popped " << count.load() << " items, sum " << sum.load()
              << " (expected 5 and 15)" << verdict(ok) << "\n\n";
    return ok;
}

// --- 3. What each operation does once closed -----------------------------
bool operations_after_close() {
    std::cout << "3. push / try_pop / pop after close()\n";
    ThreadSafeQueue<int> queue;
    queue.push(7);
    queue.close();
    queue.close(); // twice is fine

    const bool push_refused = !queue.push(8);
    const auto first = queue.try_pop();  // 7: still drains
    const auto second = queue.try_pop(); // empty
    const auto third = queue.pop();      // closed + empty: returns, no wait

    const bool ok = push_refused && first == 7 && !second && !third && queue.closed();
    std::cout << "   push refused: " << std::boolalpha << push_refused
              << ", try_pop: " << (first ? *first : -1)
              << ", then try_pop/pop: nullopt" << verdict(ok) << "\n\n";
    return ok;
}

// --- 4. The Day 4 run, without poison pills ------------------------------
bool stress_with_close(int producers, int consumers, int items) {
    std::cout << "4. " << producers << " producers, " << consumers << " consumers, " << items
              << " items each, stopped with close()\n";
    ThreadSafeQueue<Item> queue;
    std::vector<std::vector<Item>> consumed(static_cast<std::size_t>(consumers));

    std::vector<std::thread> consumer_threads;
    for (int c = 0; c < consumers; ++c) {
        consumer_threads.emplace_back([&queue, &mine = consumed[static_cast<std::size_t>(c)]] {
            // The whole consumer loop. No special item, no count of
            // consumers: pop() says when to stop.
            while (auto item = queue.pop()) {
                mine.push_back(*item);
            }
        });
    }

    std::vector<std::thread> producer_threads;
    for (int p = 0; p < producers; ++p) {
        producer_threads.emplace_back([&queue, p, items] {
            for (int seq = 0; seq < items; ++seq) queue.push(Item{p, seq});
        });
    }

    // The shutdown order: producers finish, THEN close, THEN consumers
    // finish (after draining what's left).
    for (auto& t : producer_threads) t.join();
    queue.close();
    for (auto& t : consumer_threads) t.join();

    const bool ok = validate(consumed, producers, items) && queue.empty();
    std::cout << "\n";
    return ok;
}

} // namespace

int main(int argc, char* argv[]) {
    const int producers = argc > 1 ? std::atoi(argv[1]) : 4;
    const int consumers = argc > 2 ? std::atoi(argv[2]) : 4;
    const int items = argc > 3 ? std::atoi(argv[3]) : 10000;
    if (producers <= 0 || consumers <= 0 || items < 0) {
        std::cerr << "usage: " << argv[0] << " [producers > 0] [consumers > 0] [items >= 0]\n";
        return 2;
    }

    bool ok = wake_blocked_consumers();
    ok = drain_after_close() && ok;
    ok = operations_after_close() && ok;
    ok = stress_with_close(producers, consumers, items) && ok;
    std::cout << (ok ? "all scenarios OK" : "SOME SCENARIO FAILED") << "\n";
    return ok ? 0 : 1;
}
