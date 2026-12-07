#include "threadpool/ThreadPool.hpp"
#include "check.hpp"

#include <atomic>
#include <chrono>
#include <future>
#include <numeric>
#include <thread>
#include <vector>

// Test: the pool under concurrent use (Days 2 and 4).
// Threads count into atomics and main CHECKs after the joins:
// check::failures is a plain int, not safe to touch from threads.

using threadpool::ThreadPool;
using namespace std::chrono_literals;

void runs_n_tasks_at_the_same_time() {
    // N tasks that each wait until all N have started. They can only all
    // get past the wait if N workers run them at the same time. If the
    // pool ran fewer in parallel, they'd give up after 5 s and report it.
    constexpr int kThreads = 4;
    ThreadPool pool(kThreads);
    std::atomic<int> started{0};
    std::vector<std::future<bool>> results;

    for (int i = 0; i < kThreads; ++i) {
        results.push_back(pool.submit([&started] {
            ++started;
            const auto deadline = std::chrono::steady_clock::now() + 5s;
            while (started.load() < kThreads) {
                if (std::chrono::steady_clock::now() > deadline) return false;
                std::this_thread::yield();
            }
            return true;
        }));
    }

    bool all_met = true;
    for (auto& r : results) all_met = r.get() && all_met;
    CHECK(all_met);
}

void every_task_runs_exactly_once() {
    // Task i adds 1 to slot i. Afterwards every slot must be exactly 1:
    // 0 = lost, 2 = run twice.
    constexpr int kTasks = 20000;
    std::vector<std::atomic<int>> runs(kTasks);
    {
        ThreadPool pool(4);
        for (int i = 0; i < kTasks; ++i) {
            auto f = pool.submit([&runs, i] { ++runs[static_cast<std::size_t>(i)]; });
            (void)f; // shutdown at the end of the scope waits for all of them
        }
    }
    int wrong = 0;
    for (const auto& r : runs) wrong += r.load() == 1 ? 0 : 1;
    CHECK(wrong == 0);
}

void submit_from_several_threads() {
    // 4 client threads submit 2500 tasks each to one pool, at the same
    // time. submit() itself must be thread-safe.
    constexpr int kClients = 4;
    constexpr int kPerClient = 2500;
    ThreadPool pool(4);
    std::vector<std::vector<std::future<int>>> futures(kClients);

    std::vector<std::thread> clients;
    for (int c = 0; c < kClients; ++c) {
        clients.emplace_back([&pool, &mine = futures[static_cast<std::size_t>(c)], c] {
            for (int i = 0; i < kPerClient; ++i) {
                const int value = c * kPerClient + i;
                mine.push_back(pool.submit([value] { return value; }));
            }
        });
    }
    for (auto& t : clients) t.join();

    long long total = 0;
    bool each_ok = true;
    for (int c = 0; c < kClients; ++c) {
        for (int i = 0; i < kPerClient; ++i) {
            const int got = futures[static_cast<std::size_t>(c)][static_cast<std::size_t>(i)].get();
            each_ok = each_ok && got == c * kPerClient + i;
            total += got;
        }
    }
    const long long n = kClients * kPerClient;
    CHECK(each_ok);
    CHECK(total == (n - 1) * n / 2);
}

void chunked_sum_matches_the_formula() {
    // Day 4: the sum of 1..n split in chunks, read-only shared input.
    constexpr long long kN = 1000000;
    std::vector<long long> numbers(kN);
    std::iota(numbers.begin(), numbers.end(), 1LL);
    ThreadPool pool(4);

    std::vector<std::future<long long>> partials;
    constexpr long long kChunk = kN / 10;
    for (long long begin = 0; begin < kN; begin += kChunk) {
        partials.push_back(pool.submit([&numbers, begin] {
            const auto first = numbers.begin() + static_cast<std::ptrdiff_t>(begin);
            return std::accumulate(first, first + kChunk, 0LL);
        }));
    }
    long long total = 0;
    for (auto& f : partials) total += f.get();

    CHECK(total == kN * (kN + 1) / 2);
}

void tasks_can_submit_more_tasks() {
    // A task may submit() to its own pool (it just must not get() the
    // inner future while that could starve the pool: see the README).
    ThreadPool pool(2);
    std::atomic<int> inner_ran{0};

    auto outer = pool.submit([&pool, &inner_ran] {
        for (int i = 0; i < 10; ++i) {
            auto f = pool.submit([&inner_ran] { ++inner_ran; });
            (void)f;
        }
    });
    outer.get();
    pool.shutdown(); // runs the 10 inner tasks before returning

    CHECK(inner_ran == 10);
}

int main() {
    runs_n_tasks_at_the_same_time();
    every_task_runs_exactly_once();
    submit_from_several_threads();
    chunked_sum_matches_the_formula();
    tasks_can_submit_more_tasks();
    return check::report("pool_concurrencia");
}
