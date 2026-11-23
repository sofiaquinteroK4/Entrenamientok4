// Day 5: several producers, several consumers, the same BlockingQueue.
//
//   ./demo_multi_productor_consumidor [producers] [consumers] [items] [capacity]
//   (default 3 4 1000 8; items = per producer)
//
// Each item says who made it and its sequence number: {producer, seq}.
// Consumers keep what they popped; nobody prints during the run (the
// cout lock would serialize the threads and hide the concurrency).
// After joining, main validates the run:
//   1. Count:     consumed == producers * items.
//   2. Exactly once: every {producer, seq} appears once (none lost,
//                 none duplicated).
//   3. Order:     within ONE consumer, each producer's items appear in
//                 increasing seq. The queue is FIFO and a producer pushes
//                 its items in order, so a consumer can never see seq 5
//                 before seq 3 from the same producer. Across consumers
//                 there's no global order, and that's expected.

#include "concurrency/BlockingQueue.hpp"

#include <cstddef>
#include <cstdlib>
#include <iomanip>
#include <iostream>
#include <thread>
#include <vector>

namespace {

struct Item {
    int producer;
    int seq;
};

} // namespace

int main(int argc, char* argv[]) {
    const int producers = argc > 1 ? std::atoi(argv[1]) : 3;
    const int consumers = argc > 2 ? std::atoi(argv[2]) : 4;
    const int items = argc > 3 ? std::atoi(argv[3]) : 1000;
    const int capacity = argc > 4 ? std::atoi(argv[4]) : 8;
    if (producers <= 0 || consumers <= 0 || items < 0 || capacity <= 0) {
        std::cerr << "usage: " << argv[0]
                  << " [producers > 0] [consumers > 0] [items >= 0] [capacity > 0]\n";
        return 2;
    }

    concurrency::BlockingQueue<Item> queue(static_cast<std::size_t>(capacity));
    // One vector per consumer: each thread writes only its own.
    std::vector<std::vector<Item>> consumed(static_cast<std::size_t>(consumers));

    std::vector<std::thread> consumer_threads;
    for (int c = 0; c < consumers; ++c) {
        consumer_threads.emplace_back([&queue, &mine = consumed[static_cast<std::size_t>(c)]] {
            while (auto item = queue.pop()) {
                mine.push_back(*item);
            }
        });
    }

    std::vector<std::thread> producer_threads;
    for (int p = 0; p < producers; ++p) {
        producer_threads.emplace_back([&queue, p, items] {
            for (int seq = 0; seq < items; ++seq) {
                queue.push(Item{p, seq});
            }
        });
    }

    // The new problem on Day 5: WHO closes the queue? No single producer
    // can, because the others may still be pushing. So main waits for
    // all of them, then closes. Consumers stop only after that.
    for (auto& t : producer_threads) t.join();
    queue.close();
    for (auto& t : consumer_threads) t.join();

    // --- Validation ---------------------------------------------------------
    const auto P = static_cast<std::size_t>(producers);
    const auto N = static_cast<std::size_t>(items);
    std::vector<std::vector<int>> seen(P, std::vector<int>(N, 0));
    std::size_t total = 0;
    bool order_ok = true;

    std::cout << "consumer | items | per producer\n";
    for (std::size_t c = 0; c < consumed.size(); ++c) {
        std::vector<int> last_seq(P, -1);
        std::vector<std::size_t> per_producer(P, 0);
        for (const Item& item : consumed[c]) {
            const auto p = static_cast<std::size_t>(item.producer);
            ++seen[p][static_cast<std::size_t>(item.seq)];
            ++per_producer[p];
            if (item.seq <= last_seq[p]) {
                order_ok = false;
            }
            last_seq[p] = item.seq;
        }
        total += consumed[c].size();
        std::cout << std::setw(8) << c << " | " << std::setw(5) << consumed[c].size() << " |";
        for (std::size_t n : per_producer) std::cout << " " << std::setw(5) << n;
        std::cout << "\n";
    }

    std::size_t missing = 0;
    std::size_t duplicated = 0;
    for (const auto& row : seen) {
        for (int count : row) {
            if (count == 0) ++missing;
            if (count > 1) ++duplicated;
        }
    }

    const bool count_ok = total == P * N;
    std::cout << "\n1. count:        " << total << " of " << P * N << (count_ok ? "  OK" : "  FAIL")
              << "\n2. exactly once: " << missing << " missing, " << duplicated << " duplicated"
              << (missing == 0 && duplicated == 0 ? "  OK" : "  FAIL")
              << "\n3. FIFO order per producer within each consumer:"
              << (order_ok ? "  OK" : "  FAIL") << "\n";
    return count_ok && missing == 0 && duplicated == 0 && order_ok ? 0 : 1;
}
