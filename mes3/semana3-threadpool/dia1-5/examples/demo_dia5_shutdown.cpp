// Day 5: shutting the pool down correctly.
//
//   ./demo_dia5_shutdown
//
// Five scenarios, each checked; the exit code is 0 only if all pass:
//   1. shutdown() with tasks still queued: they all run first.
//   2. submit() after shutdown() throws, and nothing is queued.
//   3. The destructor waits for a task that is still running.
//   4. shutdown() twice, and from two threads at once.
//   5. An idle pool shuts down at once (workers asleep in pop()).

#include "threadpool/ThreadPool.hpp"

#include <atomic>
#include <chrono>
#include <future>
#include <iostream>
#include <stdexcept>
#include <thread>
#include <vector>

namespace {

using threadpool::ThreadPool;
using namespace std::chrono;

const char* verdict(bool ok) { return ok ? "  OK" : "  FAIL"; }

bool pending_tasks_run() {
    std::cout << "1. 1 worker, 20 tasks of 5 ms queued, then shutdown()\n";
    ThreadPool pool(1);
    std::atomic<int> done{0};
    std::vector<std::future<int>> results;
    for (int i = 0; i < 20; ++i) {
        results.push_back(pool.submit([&done, i] {
            std::this_thread::sleep_for(milliseconds(5));
            ++done;
            return i;
        }));
    }
    const int done_before = done.load(); // at most 1 or 2 by now
    pool.shutdown();                     // blocks until all 20 ran
    bool values_ok = true;
    for (int i = 0; i < 20; ++i) values_ok = values_ok && results[static_cast<std::size_t>(i)].get() == i;

    const bool ok = done.load() == 20 && values_ok;
    std::cout << "   done when shutdown() was called: " << done_before
              << ", after it returned: " << done.load()
              << "; every future has its value: " << std::boolalpha << values_ok << verdict(ok)
              << "\n\n";
    return ok;
}

bool submit_after_shutdown_throws() {
    std::cout << "2. submit() after shutdown()\n";
    ThreadPool pool(2);
    pool.shutdown();
    bool threw = false;
    try {
        auto f = pool.submit([] { return 1; });
        (void)f;
    } catch (const std::runtime_error& e) {
        threw = true;
        std::cout << "   threw: \"" << e.what() << "\"";
    }
    std::cout << verdict(threw) << "\n\n";
    return threw;
}

bool destructor_waits() {
    std::cout << "3. pool destroyed while a 100 ms task is running\n";
    std::atomic<bool> finished{false};
    const auto t0 = steady_clock::now();
    {
        ThreadPool pool(2);
        auto f = pool.submit([&finished] {
            std::this_thread::sleep_for(milliseconds(100));
            finished = true;
        });
        (void)f; // not even waiting on the future: the destructor does it
    }
    const auto ms = duration_cast<milliseconds>(steady_clock::now() - t0).count();
    const bool ok = finished.load();
    std::cout << "   task finished before the scope ended: " << std::boolalpha << ok << " ("
              << ms << " ms)" << verdict(ok) << "\n\n";
    return ok;
}

bool shutdown_twice_and_concurrently() {
    std::cout << "4. shutdown() twice, and from 2 threads at once\n";
    ThreadPool first(2);
    first.shutdown();
    first.shutdown(); // nothing left to join: returns at once

    ThreadPool second(4);
    std::atomic<int> ran{0};
    for (int i = 0; i < 100; ++i) {
        auto f = second.submit([&ran] { ++ran; });
        (void)f;
    }
    std::thread a([&second] { second.shutdown(); });
    std::thread b([&second] { second.shutdown(); });
    a.join();
    b.join();

    const bool ok = ran.load() == 100;
    std::cout << "   tasks run: " << ran.load() << " of 100, no crash, no hang" << verdict(ok)
              << "\n\n";
    return ok;
}

bool idle_pool_stops_quickly() {
    std::cout << "5. idle pool of 8: shutdown()\n";
    ThreadPool pool(8);
    std::this_thread::sleep_for(milliseconds(20)); // workers asleep in pop()
    const auto t0 = steady_clock::now();
    pool.shutdown(); // close() wakes all of them
    const auto us = duration_cast<microseconds>(steady_clock::now() - t0).count();
    const bool ok = us < 1000000; // generous: in practice well under 1 ms
    std::cout << "   joined 8 workers in " << us << " us" << verdict(ok) << "\n\n";
    return ok;
}

} // namespace

int main() {
    bool ok = pending_tasks_run();
    ok = submit_after_shutdown_throws() && ok;
    ok = destructor_waits() && ok;
    ok = shutdown_twice_and_concurrently() && ok;
    ok = idle_pool_stops_quickly() && ok;
    std::cout << (ok ? "all scenarios OK" : "SOME SCENARIO FAILED") << "\n";
    return ok ? 0 : 1;
}
