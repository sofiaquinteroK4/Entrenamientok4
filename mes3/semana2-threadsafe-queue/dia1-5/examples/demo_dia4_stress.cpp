// Day 4: manual tests — many threads pushing and popping at the same time.
//
//   ./demo_dia4_stress [producers] [consumers] [items]
//   (default 4 4 10000; items = per producer)
//
// Consumers start first, so pops and pushes overlap from the beginning.
// Half of the consumers use the blocking pop(); the other half poll with
// try_pop() and yield when the queue is empty. Both kinds compete for the
// same items, and validate() checks nothing is lost, duplicated or
// reordered (see validation.hpp).
//
// How do consumers stop? On Day 4 the queue has no close() yet, so this
// demo uses the classic workaround: a POISON PILL. After every producer
// has finished, main pushes one special item {-1, -1} per consumer; a
// consumer that pops one stops. It works, but it has problems that Day 5
// fixes (see the README): main must know how many consumers there are,
// the item type needs a "special" value, and nothing stops a late
// producer from pushing after the pills.

#include "concurrency/ThreadSafeQueue.hpp"
#include "validation.hpp"

#include <chrono>
#include <cstddef>
#include <cstdlib>
#include <iostream>
#include <thread>
#include <vector>

namespace {

constexpr Item kPill{-1, -1};

bool is_pill(const Item& item) { return item.producer == kPill.producer; }

} // namespace

int main(int argc, char* argv[]) {
    const int producers = argc > 1 ? std::atoi(argv[1]) : 4;
    const int consumers = argc > 2 ? std::atoi(argv[2]) : 4;
    const int items = argc > 3 ? std::atoi(argv[3]) : 10000;
    if (producers <= 0 || consumers <= 0 || items < 0) {
        std::cerr << "usage: " << argv[0] << " [producers > 0] [consumers > 0] [items >= 0]\n";
        return 2;
    }

    concurrency::ThreadSafeQueue<Item> queue;
    std::vector<std::vector<Item>> consumed(static_cast<std::size_t>(consumers));
    const auto start = std::chrono::steady_clock::now();

    std::vector<std::thread> consumer_threads;
    for (int c = 0; c < consumers; ++c) {
        auto& mine = consumed[static_cast<std::size_t>(c)];
        if (c % 2 == 0) {
            // Blocking consumer: sleeps in pop() while the queue is empty.
            consumer_threads.emplace_back([&queue, &mine] {
                for (;;) {
                    auto item = queue.pop(); // never nullopt: nobody closes
                    if (!item || is_pill(*item)) return;
                    mine.push_back(*item);
                }
            });
        } else {
            // Polling consumer: try_pop() never blocks, so it must decide
            // what to do when the queue is empty. Here: yield and retry.
            // It burns CPU while waiting; that's the price of try_pop()
            // as a main loop, and why pop() exists.
            consumer_threads.emplace_back([&queue, &mine] {
                for (;;) {
                    auto item = queue.try_pop();
                    if (!item) {
                        std::this_thread::yield();
                        continue;
                    }
                    if (is_pill(*item)) return;
                    mine.push_back(*item);
                }
            });
        }
    }

    std::vector<std::thread> producer_threads;
    for (int p = 0; p < producers; ++p) {
        producer_threads.emplace_back([&queue, p, items] {
            for (int seq = 0; seq < items; ++seq) {
                queue.push(Item{p, seq});
            }
        });
    }

    // Pills go in only after every real item: the queue is FIFO, so each
    // consumer sees all the real items before any pill... as long as no
    // producer is still running. That's why main joins them first.
    for (auto& t : producer_threads) t.join();
    for (int c = 0; c < consumers; ++c) queue.push(kPill);
    for (auto& t : consumer_threads) t.join();

    const auto ms = std::chrono::duration_cast<std::chrono::milliseconds>(
                        std::chrono::steady_clock::now() - start)
                        .count();
    std::cout << producers << " producers, " << consumers << " consumers (even = pop, odd = try_pop), "
              << items << " items each, " << ms << " ms\n\n";

    const bool ok = validate(consumed, producers, items);
    const bool drained = queue.empty(); // every pill was taken, nothing left
    std::cout << "4. queue empty at the end:" << (drained ? "  OK" : "  FAIL") << "\n";
    return ok && drained ? 0 : 1;
}
