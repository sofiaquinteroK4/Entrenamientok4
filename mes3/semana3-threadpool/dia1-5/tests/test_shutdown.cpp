#include "threadpool/ThreadPool.hpp"
#include "check.hpp"

#include <atomic>
#include <chrono>
#include <future>
#include <stdexcept>
#include <thread>
#include <vector>

// Test: shutting the pool down (Day 5). A shutdown that forgets to wake
// or join a worker makes these tests hang; CTest's TIMEOUT turns that
// into a failure. Threads count into atomics, main CHECKs after joins.

using threadpool::ThreadPool;
using namespace std::chrono_literals;

void queued_tasks_run_before_shutdown_returns() {
    // One worker held by a gate, so all 20 tasks are still queued when
    // shutdown() starts. They must all run, and all futures get a value.
    ThreadPool pool(1);
    std::promise<void> gate;
    std::shared_future<void> open = gate.get_future().share();
    std::atomic<int> ran{0};

    auto blocker = pool.submit([open] { open.wait(); });
    std::vector<std::future<int>> results;
    for (int i = 0; i < 20; ++i) {
        results.push_back(pool.submit([&ran, i] { ++ran; return i; }));
    }
    std::thread stopper([&pool] { pool.shutdown(); });
    std::this_thread::sleep_for(20ms); // shutdown() is waiting on the worker
    gate.set_value();
    stopper.join();

    CHECK(ran == 20);
    bool values_ok = true;
    for (int i = 0; i < 20; ++i) values_ok = values_ok && results[static_cast<std::size_t>(i)].get() == i;
    CHECK(values_ok);
    blocker.get();
}

void submit_after_shutdown_throws() {
    ThreadPool pool(2);
    pool.shutdown();

    CHECK_THROWS(pool.submit([] { return 1; }), std::runtime_error);
}

void submit_during_shutdown_either_runs_or_throws() {
    // A client keeps submitting while another thread shuts down. Every
    // submit either throws, or its task runs: no future may be left
    // without a value (broken_promise) or hang.
    for (int round = 0; round < 50; ++round) {
        ThreadPool pool(2);
        std::atomic<int> accepted{0};
        std::atomic<int> ran{0};
        std::thread client([&] {
            for (int i = 0; i < 1000; ++i) {
                try {
                    auto f = pool.submit([&ran] { ++ran; });
                    (void)f;
                    ++accepted;
                } catch (const std::runtime_error&) {
                    return; // shut down: stop submitting
                }
            }
        });
        pool.shutdown();
        client.join();
        // Every accepted push happened before close(), so the first
        // shutdown() already drained it.
        CHECK(ran == accepted);
    }
}

void destructor_waits_for_running_and_queued_tasks() {
    std::atomic<int> finished{0};
    {
        ThreadPool pool(2);
        for (int i = 0; i < 6; ++i) {
            auto f = pool.submit([&finished] {
                std::this_thread::sleep_for(10ms);
                ++finished;
            });
            (void)f;
        }
    } // ~ThreadPool

    CHECK(finished == 6);
}

void shutdown_twice_is_harmless() {
    ThreadPool pool(3);
    auto f = pool.submit([] { return 5; });

    pool.shutdown();
    pool.shutdown();

    CHECK(f.get() == 5);
}

void concurrent_shutdown_calls() {
    // Without the mutex in shutdown(), two threads could join() the same
    // std::thread (undefined behavior / std::system_error).
    for (int round = 0; round < 50; ++round) {
        ThreadPool pool(4);
        std::atomic<int> ran{0};
        for (int i = 0; i < 50; ++i) {
            auto f = pool.submit([&ran] { ++ran; });
            (void)f;
        }
        std::thread a([&pool] { pool.shutdown(); });
        std::thread b([&pool] { pool.shutdown(); });
        a.join();
        b.join();
        CHECK(ran == 50);
    }
}

void idle_pool_shuts_down() {
    // Workers asleep in pop(): close() must wake every one of them.
    ThreadPool pool(8);
    std::this_thread::sleep_for(20ms);

    pool.shutdown();

    CHECK(true); // reaching here is the check (a hang hits the TIMEOUT)
}

void many_short_lived_pools() {
    // Create and destroy pools in a loop, with and without tasks: no
    // worker may outlive its pool (TSan/ASan would flag it), none hangs.
    for (int round = 0; round < 200; ++round) {
        ThreadPool pool(3);
        if (round % 2 == 0) {
            auto f = pool.submit([round] { return round; });
            CHECK(f.get() == round);
        }
    }
}

int main() {
    queued_tasks_run_before_shutdown_returns();
    submit_after_shutdown_throws();
    submit_during_shutdown_either_runs_or_throws();
    destructor_waits_for_running_and_queued_tasks();
    shutdown_twice_is_harmless();
    concurrent_shutdown_calls();
    idle_pool_shuts_down();
    many_short_lived_pools();
    return check::report("pool_shutdown");
}
