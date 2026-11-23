#include "concurrency/BlockingQueue.hpp"
#include "check.hpp"

#include <cstddef>
#include <thread>
#include <vector>

// Test: Days 4-5 under load. The same three properties the Day 5 demo
// prints (count, exactly once, FIFO per producer within a consumer),
// checked for several thread/capacity combinations. Capacity 1 is the
// harshest: producers and consumers block on almost every operation.
//
// A concurrency bug may only show up in some runs, so each combination
// is repeated. Passing doesn't prove there's no race; for that, also
// run these tests under ThreadSanitizer (see the README).

using concurrency::BlockingQueue;

struct Item {
    int producer;
    int seq;
};

void run(int producers, int consumers, int items, std::size_t capacity) {
    BlockingQueue<Item> queue(capacity);
    std::vector<std::vector<Item>> consumed(static_cast<std::size_t>(consumers));

    std::vector<std::thread> threads;
    for (auto& mine : consumed) {
        threads.emplace_back([&queue, &mine] {
            while (auto item = queue.pop()) mine.push_back(*item);
        });
    }
    std::vector<std::thread> producer_threads;
    for (int p = 0; p < producers; ++p) {
        producer_threads.emplace_back([&queue, p, items] {
            for (int seq = 0; seq < items; ++seq) queue.push(Item{p, seq});
        });
    }
    for (auto& t : producer_threads) t.join();
    queue.close();
    for (auto& t : threads) t.join();

    const auto P = static_cast<std::size_t>(producers);
    const auto N = static_cast<std::size_t>(items);
    std::vector<std::vector<int>> seen(P, std::vector<int>(N, 0));
    std::size_t total = 0;
    bool order_ok = true;
    for (const auto& mine : consumed) {
        std::vector<int> last(P, -1);
        for (const Item& item : mine) {
            const auto p = static_cast<std::size_t>(item.producer);
            ++seen[p][static_cast<std::size_t>(item.seq)];
            if (item.seq <= last[p]) order_ok = false;
            last[p] = item.seq;
        }
        total += mine.size();
    }
    bool exactly_once = true;
    for (const auto& row : seen) {
        for (int count : row) {
            if (count != 1) exactly_once = false;
        }
    }

    CHECK(total == P * N);
    CHECK(exactly_once);
    CHECK(order_ok);
}

void one_producer_one_consumer_keeps_global_order() {
    // Day 4: with a single consumer, FIFO means the exact push order.
    BlockingQueue<int> queue(4);
    std::vector<int> received;
    std::thread consumer([&] {
        while (auto item = queue.pop()) received.push_back(*item);
    });
    for (int i = 0; i < 10000; ++i) queue.push(i);
    queue.close();
    consumer.join();

    bool in_order = received.size() == 10000;
    for (std::size_t i = 0; in_order && i < received.size(); ++i) {
        in_order = received[i] == static_cast<int>(i);
    }
    CHECK(in_order);
}

int main() {
    one_producer_one_consumer_keeps_global_order();
    for (int repeat = 0; repeat < 5; ++repeat) {
        run(1, 1, 2000, 1);
        run(4, 1, 2000, 8);
        run(1, 4, 2000, 8);
        run(4, 4, 2000, 1);
        run(8, 3, 1000, 16);
    }
    return check::report("test_concurrencia");
}
