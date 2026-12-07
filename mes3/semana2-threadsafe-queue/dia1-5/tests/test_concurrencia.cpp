#include "concurrency/ThreadSafeQueue.hpp"
#include "check.hpp"

#include <atomic>
#include <cstddef>
#include <thread>
#include <vector>

// Test: many threads pushing and popping at once (Day 4), stopped with
// close() (Day 5). Same three checks as the demos:
//   1. count, 2. every {producer, seq} exactly once, 3. per-producer FIFO
//   order within each consumer.
// Consumers can be blocking (pop) or polling (try_pop + yield); both
// compete for the same items.

using concurrency::ThreadSafeQueue;

struct Item {
    int producer;
    int seq;
};

enum class Mode { blocking, polling, mixed };

void run(int producers, int consumers, int items, Mode mode) {
    ThreadSafeQueue<Item> queue;
    std::vector<std::vector<Item>> consumed(static_cast<std::size_t>(consumers));
    std::atomic<bool> producers_done{false};

    std::vector<std::thread> consumer_threads;
    for (int c = 0; c < consumers; ++c) {
        auto& mine = consumed[static_cast<std::size_t>(c)];
        const bool polling = mode == Mode::polling || (mode == Mode::mixed && c % 2 == 1);
        if (polling) {
            consumer_threads.emplace_back([&queue, &mine, &producers_done] {
                // try_pop never blocks, so a polling consumer needs its
                // own stop rule: queue closed AND nothing left. Read
                // producers_done BEFORE try_pop: if it was already true
                // and try_pop finds nothing, nothing more can arrive.
                for (;;) {
                    const bool done = producers_done.load();
                    if (auto item = queue.try_pop()) {
                        mine.push_back(*item);
                    } else if (done) {
                        return;
                    } else {
                        std::this_thread::yield();
                    }
                }
            });
        } else {
            consumer_threads.emplace_back([&queue, &mine] {
                while (auto item = queue.pop()) mine.push_back(*item);
            });
        }
    }

    std::vector<std::thread> producer_threads;
    for (int p = 0; p < producers; ++p) {
        producer_threads.emplace_back([&queue, p, items] {
            for (int seq = 0; seq < items; ++seq) queue.push(Item{p, seq});
        });
    }
    for (auto& t : producer_threads) t.join();
    queue.close();
    producers_done = true;
    for (auto& t : consumer_threads) t.join();

    const auto P = static_cast<std::size_t>(producers);
    const auto N = static_cast<std::size_t>(items);
    std::vector<std::vector<int>> seen(P, std::vector<int>(N, 0));
    std::size_t total = 0;
    bool order_ok = true;
    for (const auto& mine : consumed) {
        std::vector<int> last_seq(P, -1);
        for (const Item& item : mine) {
            const auto p = static_cast<std::size_t>(item.producer);
            ++seen[p][static_cast<std::size_t>(item.seq)];
            if (item.seq <= last_seq[p]) order_ok = false;
            last_seq[p] = item.seq;
        }
        total += mine.size();
    }
    bool once_ok = true;
    for (const auto& row : seen) {
        for (int count : row) once_ok = once_ok && count == 1;
    }

    CHECK(total == P * N);
    CHECK(once_ok);
    CHECK(order_ok);
    CHECK(queue.empty());
}

void one_to_one_keeps_exact_order() {
    // One producer, one consumer: the consumer sees EVERYTHING in order.
    ThreadSafeQueue<int> queue;
    std::vector<int> got;
    std::thread consumer([&] {
        while (auto item = queue.pop()) got.push_back(*item);
    });
    for (int i = 0; i < 20000; ++i) queue.push(i);
    queue.close();
    consumer.join();

    bool in_order = got.size() == 20000;
    for (std::size_t i = 0; in_order && i < got.size(); ++i) {
        in_order = got[i] == static_cast<int>(i);
    }
    CHECK(in_order);
}

void woken_consumer_can_lose_the_item() {
    // Why pop() needs the predicate loop and not a single `if`: a
    // consumer woken by notify_one isn't guaranteed the item. A thread
    // that wasn't waiting (here, try_pop "thieves") can take the mutex
    // first and steal it. The woken consumer must then wait again. With
    // an `if`, it finds the deque empty and returns nullopt as if the
    // queue were closed: the consumer quits early, while items are still
    // coming. So the check is: pop() returned nullopt only after close()
    // (closed() never goes back to false, so reading it afterwards is
    // enough).
    // The producer pushes slowly so the queue is almost always empty and
    // every push becomes a race between a waiter and the thieves.
    constexpr int kItems = 20000;
    constexpr int kWaiters = 4;
    constexpr int kThieves = 4;
    ThreadSafeQueue<int> queue;
    std::atomic<bool> producer_done{false};
    std::atomic<int> early_nullopt{0};
    std::vector<std::vector<int>> got(kWaiters + kThieves);

    std::vector<std::thread> threads;
    for (int w = 0; w < kWaiters; ++w) {
        threads.emplace_back([&queue, &early_nullopt, &mine = got[static_cast<std::size_t>(w)]] {
            while (auto item = queue.pop()) mine.push_back(*item);
            if (!queue.closed()) ++early_nullopt; // nullopt while still open
        });
    }
    for (int t = 0; t < kThieves; ++t) {
        threads.emplace_back([&queue, &producer_done,
                              &mine = got[static_cast<std::size_t>(kWaiters + t)]] {
            for (;;) {
                const bool done = producer_done.load();
                if (auto item = queue.try_pop()) {
                    mine.push_back(*item);
                } else if (done) {
                    return;
                }
            }
        });
    }
    for (int i = 0; i < kItems; ++i) {
        queue.push(i);
        std::this_thread::yield();
    }
    queue.close();
    producer_done = true;
    for (auto& t : threads) t.join();

    std::vector<int> seen(kItems, 0);
    bool in_range = true;
    std::size_t total = 0;
    for (const auto& mine : got) {
        for (int v : mine) {
            if (v < 0 || v >= kItems) {
                in_range = false;
                continue;
            }
            ++seen[static_cast<std::size_t>(v)];
        }
        total += mine.size();
    }
    bool once = true;
    for (int c : seen) once = once && c == 1;
    CHECK(early_nullopt == 0);
    CHECK(in_range);
    CHECK(total == kItems);
    CHECK(once);
}

int main() {
    one_to_one_keeps_exact_order();
    woken_consumer_can_lose_the_item();
    for (int repeat = 0; repeat < 5; ++repeat) {
        run(4, 1, 5000, Mode::blocking);
        run(1, 4, 5000, Mode::blocking);
        run(4, 4, 5000, Mode::blocking);
        run(8, 3, 2000, Mode::blocking);
        run(4, 4, 5000, Mode::polling);
        run(4, 4, 5000, Mode::mixed);
    }
    return check::report("tsqueue_concurrencia");
}
