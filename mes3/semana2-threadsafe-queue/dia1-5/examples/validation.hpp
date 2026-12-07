#pragma once

// Shared by the Day 4 and Day 5 demos: the item they push, and the
// check that runs after every thread has been joined.
//
// Each item says who made it and its sequence number: {producer, seq}.
// Each consumer stores what it popped in its own vector (no sharing, no
// printing during the run). Then validate() checks:
//   1. Count:        consumed == producers * items  (nothing lost)
//   2. Exactly once: every {producer, seq} seen once (nothing lost, and
//                    no item popped by two consumers)
//   3. Order:        within ONE consumer, each producer's seq only
//                    increases (the queue is FIFO and each producer
//                    pushes in order). There's no global order across
//                    consumers, and that's expected.

#include <cstddef>
#include <iomanip>
#include <iostream>
#include <vector>

struct Item {
    int producer;
    int seq;
};

// Prints a per-consumer table and the three checks; true if all pass.
inline bool validate(const std::vector<std::vector<Item>>& consumed,
                     int producers, int items) {
    const auto P = static_cast<std::size_t>(producers);
    const auto N = static_cast<std::size_t>(items);
    std::vector<std::vector<int>> seen(P, std::vector<int>(N, 0));
    std::size_t total = 0;
    bool order_ok = true;
    bool range_ok = true;

    std::cout << "consumer | items | per producer\n";
    for (std::size_t c = 0; c < consumed.size(); ++c) {
        std::vector<int> last_seq(P, -1);
        std::vector<std::size_t> per_producer(P, 0);
        for (const Item& item : consumed[c]) {
            if (item.producer < 0 || item.producer >= producers || item.seq < 0 ||
                item.seq >= items) {
                range_ok = false; // garbage: never pushed by anyone
                continue;
            }
            const auto p = static_cast<std::size_t>(item.producer);
            ++seen[p][static_cast<std::size_t>(item.seq)];
            ++per_producer[p];
            if (item.seq <= last_seq[p]) order_ok = false;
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

    const bool count_ok = range_ok && total == P * N;
    const bool once_ok = missing == 0 && duplicated == 0;
    std::cout << "\n1. count:        " << total << " of " << P * N << (count_ok ? "  OK" : "  FAIL")
              << "\n2. exactly once: " << missing << " missing, " << duplicated << " duplicated"
              << (once_ok ? "  OK" : "  FAIL")
              << "\n3. FIFO order per producer within each consumer:"
              << (order_ok ? "  OK" : "  FAIL") << "\n";
    return count_ok && once_ok && order_ok;
}
