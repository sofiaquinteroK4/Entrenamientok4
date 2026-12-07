// Day 3: submit() with std::packaged_task + std::future.
//
//   ./demo_dia3_futures
//
// One section per thing a future can carry back from a worker:
//   1. results of different types from the same pool (int, string, void);
//   2. arguments: by value, by reference (std::ref), move-only;
//   3. an exception: future.get() rethrows it in the caller, and the
//      worker survives to run the next task;
//   4. the raw pieces: packaged_task + future without the pool, to see
//      what submit() does inside.

#include "threadpool/ThreadPool.hpp"

#include <future>
#include <iostream>
#include <memory>
#include <numeric>
#include <stdexcept>
#include <string>
#include <thread>
#include <vector>

namespace {

int square(int x) { return x * x; }

struct Accumulator {
    int total = 0;
    void add(int n) { total += n; }
};

} // namespace

int main() {
    threadpool::ThreadPool pool(2);

    // --- 1. Different return types, one queue ------------------------------
    std::cout << "1. Return types\n";
    std::future<int> a = pool.submit(square, 7);
    std::future<std::string> b = pool.submit([] { return std::string("hello from a worker"); });
    std::future<void> c = pool.submit([] { /* no result, but we can still wait */ });
    std::cout << "  int:    " << a.get() << "\n"
              << "  string: " << b.get() << "\n";
    c.get(); // future<void>::get(): waits, and rethrows if the task threw
    std::cout << "  void:   finished\n\n";

    // --- 2. Arguments --------------------------------------------------------
    std::cout << "2. Arguments\n";
    std::vector<int> numbers(100);
    std::iota(numbers.begin(), numbers.end(), 1);

    // By value: the task gets its own copy of the vector.
    auto by_value = pool.submit(
        [](std::vector<int> v) { return std::accumulate(v.begin(), v.end(), 0); }, numbers);

    // By reference: std::ref, like std::thread. The caller must keep the
    // object alive until the future is ready.
    Accumulator acc;
    auto by_ref = pool.submit(&Accumulator::add, &acc, 42); // member function + object
    auto by_std_ref = pool.submit([](Accumulator& target) { target.add(8); }, std::ref(acc));

    // Move-only: unique_ptr can't be copied, so it's moved into the task.
    auto owned = std::make_unique<int>(5);
    auto move_only = pool.submit([](std::unique_ptr<int> p) { return *p * 10; }, std::move(owned));

    by_ref.get();
    by_std_ref.get(); // after both: acc.total == 50, written by workers
    std::cout << "  by value (sum 1..100): " << by_value.get() << "\n"
              << "  by reference: acc.total = " << acc.total << " (42 + 8)\n"
              << "  move-only unique_ptr: " << move_only.get()
              << " (the caller's pointer is now " << (owned ? "set" : "null") << ")\n\n";

    // --- 3. Exceptions ---------------------------------------------------------
    std::cout << "3. Exceptions\n";
    auto failing = pool.submit([]() -> int { throw std::runtime_error("task failed"); });
    try {
        (void)failing.get();
        std::cout << "  no exception (WRONG)\n";
    } catch (const std::runtime_error& e) {
        std::cout << "  future.get() rethrew: \"" << e.what() << "\"\n";
    }
    // The worker that ran it is still alive: the pool keeps working.
    std::cout << "  next task after the failure: " << pool.submit(square, 9).get() << "\n\n";

    // --- 4. What submit() does, without the pool ------------------------------
    std::cout << "4. packaged_task + future by hand\n";
    std::packaged_task<int(int)> task(square); // wraps the call
    std::future<int> result = task.get_future(); // linked to the task's shared state
    std::thread worker(std::move(task), 12);     // runs it somewhere else
    std::cout << "  result.get() = " << result.get() << " (waits until the task stores it)\n";
    worker.join();

    // A task destroyed without running breaks its promise.
    std::future<int> orphan;
    {
        std::packaged_task<int()> never_run([] { return 1; });
        orphan = never_run.get_future();
    } // destroyed here, never called
    try {
        (void)orphan.get();
    } catch (const std::future_error& e) {
        std::cout << "  task destroyed without running: future_error ("
                  << (e.code() == std::future_errc::broken_promise ? "broken_promise" : "other")
                  << ")\n";
    }
}
