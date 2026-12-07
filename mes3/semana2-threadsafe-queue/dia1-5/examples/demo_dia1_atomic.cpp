// Day 1: std::atomic — atomic operations, and when a mutex isn't needed.
//
//   ./demo_dia1_atomic         the safe versions
//   ./demo_dia1_atomic race    also runs the counter with a plain int
//                              (a data race: undefined behavior; the
//                              total usually comes out wrong)
//
// The theory is in the README; each section here runs one rule.

#include <atomic>
#include <chrono>
#include <iostream>
#include <mutex>
#include <string>
#include <thread>
#include <vector>

namespace {

constexpr int kThreads = 4;
constexpr int kIncrements = 200000;
constexpr int kExpected = kThreads * kIncrements;

// Runs `body` on kThreads threads, joins them, returns the elapsed time.
template <typename Body>
long long run_threads_ms(Body body) {
    const auto start = std::chrono::steady_clock::now();
    std::vector<std::thread> threads;
    for (int t = 0; t < kThreads; ++t) {
        threads.emplace_back(body);
    }
    for (auto& th : threads) th.join();
    const auto elapsed = std::chrono::steady_clock::now() - start;
    return static_cast<long long>(
        std::chrono::duration_cast<std::chrono::milliseconds>(elapsed).count());
}

void report(const std::string& name, int total, long long ms) {
    std::cout << "  " << name << ": " << total << " / " << kExpected
              << (total == kExpected ? "  ok" : "  WRONG") << "  (" << ms
              << " ms)\n";
}

// --- 1. A counter: plain int vs mutex vs atomic --------------------------
void counters(bool run_race) {
    std::cout << "1. Counter, " << kThreads << " threads x " << kIncrements
              << " increments\n";

    if (run_race) {
        // ++counter is read, add, write: two threads can read the same
        // old value and both write old + 1. DATA RACE (undefined behavior).
        int counter = 0;
        const long long ms = run_threads_ms([&counter] {
            for (int i = 0; i < kIncrements; ++i) ++counter;
        });
        report("int (race)          ", counter, ms);
    }

    {
        int counter = 0;
        std::mutex m;
        const long long ms = run_threads_ms([&counter, &m] {
            for (int i = 0; i < kIncrements; ++i) {
                std::lock_guard<std::mutex> lock(m);
                ++counter;
            }
        });
        report("int + mutex         ", counter, ms);
    }

    {
        // ++ on an atomic is fetch_add(1): one indivisible read-modify-write.
        std::atomic<int> counter{0};
        const long long ms = run_threads_ms([&counter] {
            for (int i = 0; i < kIncrements; ++i) ++counter;
        });
        report("atomic<int>         ", counter.load(), ms);
    }

    {
        // A pure counter orders nothing else: relaxed is enough. join()
        // is what makes the final value visible to main.
        std::atomic<int> counter{0};
        const long long ms = run_threads_ms([&counter] {
            for (int i = 0; i < kIncrements; ++i) {
                counter.fetch_add(1, std::memory_order_relaxed);
            }
        });
        report("atomic<int> relaxed ", counter.load(), ms);
    }

    std::cout << "  atomic<int> lock-free here: " << std::boolalpha
              << std::atomic<int>{}.is_lock_free() << "\n\n";
}

// --- 2. A stop flag ------------------------------------------------------
// One bool, written by one thread, read by another: the textbook case
// where an atomic replaces a mutex. A plain bool would be a data race
// (and the compiler may hoist the read out of the loop: it never stops).
void stop_flag() {
    std::cout << "2. Stop flag\n";
    std::atomic<bool> stop{false};
    std::atomic<long long> iterations{0};

    std::thread worker([&stop, &iterations] {
        while (!stop.load()) {
            iterations.fetch_add(1, std::memory_order_relaxed);
        }
    });

    std::this_thread::sleep_for(std::chrono::milliseconds(20));
    stop.store(true); // the worker sees it on its next check
    worker.join();
    std::cout << "  worker stopped after " << iterations.load()
              << " iterations\n\n";
}

// --- 3. compare_exchange: an atomic maximum ------------------------------
// There's no fetch_max. The CAS loop builds it: read the current value,
// compute the new one, and store it only if nobody changed it meanwhile.
// If someone did, compare_exchange_weak loads the fresh value into
// `current` and the loop tries again.
void update_max(std::atomic<int>& max_value, int candidate) {
    int current = max_value.load();
    while (candidate > current &&
           !max_value.compare_exchange_weak(current, candidate)) {
        // `current` now holds the value another thread stored
    }
}

void atomic_max() {
    std::cout << "3. compare_exchange: maximum of values from " << kThreads
              << " threads\n";
    std::atomic<int> max_value{0};
    std::vector<std::thread> threads;
    for (int t = 0; t < kThreads; ++t) {
        threads.emplace_back([&max_value, t] {
            // Each thread offers t*1000 + 0..999; the global max is
            // (kThreads-1)*1000 + 999.
            for (int i = 0; i < 1000; ++i) update_max(max_value, t * 1000 + i);
        });
    }
    for (auto& th : threads) th.join();
    const int expected = (kThreads - 1) * 1000 + 999;
    std::cout << "  max = " << max_value.load() << " (expected " << expected
              << ")" << (max_value.load() == expected ? "  ok" : "  WRONG")
              << "\n";

    // exchange: store a new value and get the old one back, in one step.
    const int old = max_value.exchange(0);
    std::cout << "  exchange(0) returned " << old << ", now "
              << max_value.load() << "\n\n";
}

// --- 4. Where atomics are NOT enough: an invariant across two variables --
// Two accounts, total always 1000. A transfer moves 1 from a to b. Each
// variable is atomic, so there's no data race, but a reader can run
// between the two steps and see a total of 999.
constexpr int kTotal = 1000;
constexpr int kTransfers = 200000;

void two_atomics() {
    std::cout << "4. Invariant a + b == " << kTotal << " across two variables\n";

    {
        std::atomic<int> a{kTotal};
        std::atomic<int> b{0};
        std::atomic<bool> done{false};
        long long broken = 0;

        std::thread mover([&] {
            for (int i = 0; i < kTransfers; ++i) {
                a.fetch_sub(1); // step 1...
                b.fetch_add(1); // ...step 2: in between, the total is 999
                a.fetch_add(1); // and back, so it never runs out
                b.fetch_sub(1);
            }
            done.store(true);
        });
        while (!done.load()) {
            if (a.load() + b.load() != kTotal) ++broken;
        }
        mover.join();
        std::cout << "  two atomics: reader saw a broken total " << broken
                  << " times (may be 0 by luck; it's still wrong)\n";
    }

    {
        // One mutex around both variables: the transfer is one step for
        // anyone who also takes the mutex.
        int a = kTotal;
        int b = 0;
        std::mutex m;
        std::atomic<bool> done{false};
        long long broken = 0;

        std::thread mover([&] {
            for (int i = 0; i < kTransfers; ++i) {
                std::lock_guard<std::mutex> lock(m);
                --a;
                ++b;
                ++a;
                --b;
            }
            done.store(true);
        });
        while (!done.load()) {
            std::lock_guard<std::mutex> lock(m);
            if (a + b != kTotal) ++broken;
        }
        mover.join();
        std::cout << "  mutex:       reader saw a broken total " << broken
                  << " times (always 0)\n";
    }
}

} // namespace

int main(int argc, char* argv[]) {
    const bool run_race = argc > 1 && std::string(argv[1]) == "race";
    counters(run_race);
    stop_flag();
    atomic_max();
    two_atomics();
}
