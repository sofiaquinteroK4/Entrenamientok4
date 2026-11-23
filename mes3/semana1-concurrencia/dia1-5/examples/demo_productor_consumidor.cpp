// Day 4: one producer, one consumer, one shared BlockingQueue.
//
//   ./demo_productor_consumidor [items] [capacity]     (default 20 4)
//
// The producer pushes 1..items and closes the queue. The consumer pops
// until pop() returns std::nullopt. The capacity is small on purpose, so
// the trace shows the producer waiting for room ("queue full").
// At the end, main checks that the consumer got exactly 1..items, in order.

#include "concurrency/BlockingQueue.hpp"

#include <cstdlib>
#include <iostream>
#include <mutex>
#include <string>
#include <thread>
#include <vector>

namespace {

std::mutex cout_mutex;

void log(const std::string& who, const std::string& what) {
    std::lock_guard<std::mutex> lock(cout_mutex);
    std::cout << who << ": " << what << "\n";
}

} // namespace

int main(int argc, char* argv[]) {
    const int items = argc > 1 ? std::atoi(argv[1]) : 20;
    const int capacity = argc > 2 ? std::atoi(argv[2]) : 4;
    if (items < 0 || capacity <= 0) {
        std::cerr << "usage: " << argv[0] << " [items >= 0] [capacity > 0]\n";
        return 2;
    }

    concurrency::BlockingQueue<int> queue(static_cast<std::size_t>(capacity));
    std::vector<int> received; // written only by the consumer, read after join

    std::thread producer([&] {
        for (int i = 1; i <= items; ++i) {
            if (queue.size() == queue.capacity()) {
                // Just for the trace: size() is a snapshot, the consumer
                // may pop right after. push() itself decides whether to wait.
                log("producer", "queue full, waiting to push " + std::to_string(i));
            }
            queue.push(i);
            log("producer", "pushed " + std::to_string(i));
        }
        queue.close();
        log("producer", "done, queue closed");
    });

    std::thread consumer([&] {
        while (auto item = queue.pop()) { // nullopt = closed and empty
            received.push_back(*item);
            log("consumer", "                  popped " + std::to_string(*item));
        }
        log("consumer", "queue closed and empty, stopping");
    });

    producer.join();
    consumer.join();

    // Manual validation: one producer, one consumer, FIFO -> 1..items in order.
    bool ok = static_cast<int>(received.size()) == items;
    for (int i = 0; ok && i < items; ++i) {
        ok = received[static_cast<std::size_t>(i)] == i + 1;
    }
    std::cout << "\nreceived " << received.size() << " of " << items
              << " items, in order: " << (ok ? "yes" : "NO") << "\n";
    return ok ? 0 : 1;
}
