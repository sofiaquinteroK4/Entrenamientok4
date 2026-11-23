// Day 2: std::mutex — lock_guard, unique_lock, basic deadlocks.
//
//   ./demo_dia2_mutex            the safe versions
//   ./demo_dia2_mutex race       also runs the counter WITHOUT a mutex
//                                (a data race: undefined behavior; the
//                                total usually comes out wrong)
//   ./demo_dia2_mutex deadlock   runs the transfer that locks in
//                                inconsistent order: it hangs on purpose.
//                                Stop it with Ctrl-C.

#include <iostream>
#include <mutex>
#include <string>
#include <thread>
#include <vector>
#include <chrono>

namespace {

constexpr int kThreads = 4;
constexpr int kIncrements = 100000;

// --- 1. The data race ----------------------------------------------------
// ++counter is read, add, write. Two threads can read the same old value
// and both write old + 1: one increment is lost.
int unsafe_counter() {
    int counter = 0;
    std::vector<std::thread> threads;
    for (int t = 0; t < kThreads; ++t) {
        threads.emplace_back([&counter] {
            for (int i = 0; i < kIncrements; ++i) {
                ++counter; // DATA RACE (undefined behavior)
            }
        });
    }
    for (auto& th : threads) th.join();
    return counter;
}

// --- 2. lock_guard: the mutex inside the class it protects ---------------
class Counter {
public:
    void increment() {
        std::lock_guard<std::mutex> lock(mutex_); // locks here...
        ++value_;
    } // ...unlocks here, even if an exception leaves the function

    int value() const {
        std::lock_guard<std::mutex> lock(mutex_); // reading needs it too
        return value_;
    }

private:
    mutable std::mutex mutex_; // mutable: value() is const but locks
    int value_ = 0;
};

int safe_counter() {
    Counter counter;
    std::vector<std::thread> threads;
    for (int t = 0; t < kThreads; ++t) {
        threads.emplace_back([&counter] {
            for (int i = 0; i < kIncrements; ++i) {
                counter.increment();
            }
        });
    }
    for (auto& th : threads) th.join();
    return counter.value();
}

// --- 3. unique_lock: everything lock_guard does, plus control -------------
std::mutex log_mutex;
std::vector<std::string> log_lines;

void unique_lock_examples() {
    // a) Unlock early: hold the mutex only while touching shared data,
    //    not during the slow part.
    {
        std::unique_lock<std::mutex> lock(log_mutex);
        log_lines.push_back("a) wrote while locked");
        lock.unlock();
        std::this_thread::sleep_for(std::chrono::milliseconds(1)); // "slow work", unlocked
        lock.lock();
        log_lines.push_back("a) locked again for the second write");
    } // destructor unlocks only if it currently owns the mutex

    // b) try_to_lock: don't wait if someone else has it.
    {
        std::lock_guard<std::mutex> held(log_mutex); // we hold it...
        std::thread other([] {
            std::unique_lock<std::mutex> attempt(log_mutex, std::try_to_lock);
            // ...so this one can't get it, and moves on instead of waiting.
            std::cout << "b) try_to_lock from another thread got it: "
                      << std::boolalpha << attempt.owns_lock() << "\n";
        });
        other.join();
    }

    // c) A unique_lock can be moved, e.g. returned from a function that
    //    locks. lock_guard can't.
    auto lock_log = [] { return std::unique_lock<std::mutex>(log_mutex); };
    {
        std::unique_lock<std::mutex> lock = lock_log();
        log_lines.push_back("c) lock returned from a function");
    }

    for (const auto& line : log_lines) std::cout << line << "\n";
    // condition_variable::wait needs unique_lock too (Day 3): it unlocks
    // while waiting and locks again before returning.
}

// --- 4. Deadlock: two mutexes locked in opposite orders ---------------------
struct Account {
    std::mutex mutex;
    int balance;
    explicit Account(int b) : balance(b) {}
};

// BAD: locks `from` then `to`. Thread 1 does A->B (locks A, waits for B)
// while thread 2 does B->A (locks B, waits for A). Each waits for the
// other forever.
void transfer_bad(Account& from, Account& to, int amount) {
    std::lock_guard<std::mutex> lock_from(from.mutex);
    std::this_thread::sleep_for(std::chrono::microseconds(10)); // widens the window
    std::lock_guard<std::mutex> lock_to(to.mutex);
    from.balance -= amount;
    to.balance += amount;
}

// GOOD: std::scoped_lock (C++17) locks both with a deadlock-avoidance
// algorithm, whatever the order the arguments come in. (Before C++17:
// std::lock(a, b) + two lock_guard with std::adopt_lock.)
void transfer_good(Account& from, Account& to, int amount) {
    std::scoped_lock lock(from.mutex, to.mutex);
    from.balance -= amount;
    to.balance += amount;
}

template <typename Transfer>
void opposite_transfers(Transfer transfer, int rounds) {
    Account a(1000);
    Account b(1000);
    std::thread t1([&] { for (int i = 0; i < rounds; ++i) transfer(a, b, 1); });
    std::thread t2([&] { for (int i = 0; i < rounds; ++i) transfer(b, a, 1); });
    t1.join();
    t2.join();
    std::lock_guard<std::mutex> la(a.mutex);
    std::lock_guard<std::mutex> lb(b.mutex);
    std::cout << "a = " << a.balance << ", b = " << b.balance
              << ", total = " << a.balance + b.balance << " (must stay 2000)\n";
}

} // namespace

int main(int argc, char* argv[]) {
    const std::string mode = argc > 1 ? argv[1] : "";
    const int expected = kThreads * kIncrements;

    std::cout << "=== 1-2. Counter: " << kThreads << " threads x " << kIncrements
              << " increments, expected " << expected << " ===\n";
    if (mode == "race") {
        std::cout << "without mutex: " << unsafe_counter() << "\n";
    } else {
        std::cout << "(run with 'race' to see the version without a mutex)\n";
    }
    std::cout << "with lock_guard: " << safe_counter() << "\n";

    std::cout << "\n=== 3. unique_lock ===\n";
    unique_lock_examples();

    std::cout << "\n=== 4. Deadlock ===\n";
    std::cout << "scoped_lock, opposite transfers: ";
    opposite_transfers(transfer_good, 10000);
    if (mode == "deadlock") {
        std::cout << "inconsistent order (hangs; Ctrl-C to stop): " << std::flush;
        opposite_transfers(transfer_bad, 10000);
    } else {
        std::cout << "(run with 'deadlock' to see the version that hangs)\n";
    }
}
