// Day 3: std::condition_variable — wait/notify, spurious wakeups.
//
// A condition variable lets a thread sleep until another one says
// "something changed". It never carries the information itself: the
// information is a variable protected by a mutex (the "condition"),
// and waiting always means "wait until this condition is true".

#include <chrono>
#include <condition_variable>
#include <iostream>
#include <mutex>
#include <thread>
#include <vector>

namespace {

std::mutex cout_mutex; // workers print too: one line at a time

// --- 1. Basic wait/notify: a "data is ready" signal ------------------------
void ready_signal() {
    std::mutex mutex;
    std::condition_variable cv;
    bool ready = false; // the condition, protected by `mutex`
    int data = 0;

    std::thread consumer([&] {
        std::unique_lock<std::mutex> lock(mutex);
        // wait(lock, pred): if pred() is false, unlock and sleep; on
        // wakeup, lock again and re-check. Returns with the mutex held
        // and pred() true.
        cv.wait(lock, [&] { return ready; });
        std::lock_guard<std::mutex> out(cout_mutex);
        std::cout << "consumer woke up and read data = " << data << "\n";
    });

    {
        std::lock_guard<std::mutex> lock(mutex);
        data = 42;
        ready = true; // change the condition UNDER the mutex...
    }
    cv.notify_one(); // ...then notify (holding the mutex isn't needed)
    consumer.join();

    // Why the flag matters: if notify_one() ran before the consumer
    // reached wait(), a wait WITHOUT a predicate would sleep forever
    // (lost wakeup; notifications aren't stored). With the predicate,
    // the consumer sees ready == true and never sleeps.
}

// --- 2. notify_all: a start gate for several workers -----------------------
void start_gate() {
    std::mutex mutex;
    std::condition_variable cv;
    bool go = false;
    int started = 0;

    std::vector<std::thread> workers;
    for (int id = 0; id < 4; ++id) {
        workers.emplace_back([&, id] {
            std::unique_lock<std::mutex> lock(mutex);
            cv.wait(lock, [&] { return go; });
            ++started; // still holding `mutex`
            std::lock_guard<std::mutex> out(cout_mutex);
            std::cout << "worker " << id << " passed the gate\n";
        });
    }

    {
        std::lock_guard<std::mutex> lock(mutex);
        go = true;
    }
    cv.notify_all(); // notify_one would release only one of the four
    for (auto& w : workers) w.join();
    std::cout << "started: " << started << " of 4\n";
}

// --- 3. Waking up for nothing: why wait() is always in a loop ---------------
// Four threads take turns (0, 1, 2, 3, 0, 1...). After each turn,
// notify_all wakes everyone, but only one of them has the next turn: the
// rest wake up, find the condition false, and go back to sleep. A
// spurious wakeup (the OS waking a waiter with no notify at all, which
// the standard allows) looks exactly the same to the waiter, and the
// same loop handles it.
void turn_taking() {
    constexpr int kThreads = 4;
    constexpr int kRounds = 3;
    std::mutex mutex;
    std::condition_variable cv;
    int turn = 0;
    int useless_wakeups = 0; // woke up, but it wasn't my turn
    std::vector<int> order;

    std::vector<std::thread> threads;
    for (int id = 0; id < kThreads; ++id) {
        threads.emplace_back([&, id] {
            for (int round = 0; round < kRounds; ++round) {
                std::unique_lock<std::mutex> lock(mutex);
                // The loop that wait(lock, pred) writes for you.
                while (turn % kThreads != id) {
                    cv.wait(lock);
                    if (turn % kThreads != id) {
                        ++useless_wakeups;
                    }
                }
                order.push_back(id);
                ++turn;
                lock.unlock();
                cv.notify_all(); // the next thread is one of the sleepers
            }
        });
    }
    for (auto& t : threads) t.join();

    std::cout << "order:";
    for (int id : order) std::cout << " " << id;
    std::cout << "\nwakeups where the condition was still false: " << useless_wakeups
              << " (an `if` instead of `while` would have run out of turn)\n";
}

// --- 4. wait_for: waiting with a timeout -----------------------------------
void timeout() {
    std::mutex mutex;
    std::condition_variable cv;
    bool never = false;

    std::unique_lock<std::mutex> lock(mutex);
    const auto start = std::chrono::steady_clock::now();
    // Returns pred() at the end: false means it gave up on the timeout.
    const bool got_it = cv.wait_for(lock, std::chrono::milliseconds(100), [&] { return never; });
    const auto waited = std::chrono::duration_cast<std::chrono::milliseconds>(
        std::chrono::steady_clock::now() - start);
    std::cout << "wait_for returned " << std::boolalpha << got_it << " after ~"
              << waited.count() << " ms\n";
}

} // namespace

int main() {
    std::cout << "=== 1. wait/notify_one ===\n";
    ready_signal();
    std::cout << "\n=== 2. notify_all ===\n";
    start_gate();
    std::cout << "\n=== 3. Wakeups with the condition still false ===\n";
    turn_taking();
    std::cout << "\n=== 4. wait_for ===\n";
    timeout();
}
