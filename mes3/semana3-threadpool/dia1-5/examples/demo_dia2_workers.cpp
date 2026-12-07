// Day 2: the workers' life cycle.
//
//   ./demo_dia2_workers [threads] [tasks]   (default 3 9)
//
// A pool of `threads` workers runs `tasks` tasks that each sleep 50 ms
// and record which thread ran them. Nobody prints from inside a task
// (the cout lock would serialize them); main prints after collecting
// every result. It shows:
//   - the workers are created once, in the constructor, and reused for
//     every task (only `threads` distinct thread ids appear);
//   - they run tasks in parallel (total time ~ tasks/threads * 50 ms,
//     not tasks * 50 ms);
//   - at the end of main's scope, the destructor shuts the pool down
//     and joins the workers.

#include "threadpool/ThreadPool.hpp"

#include <chrono>
#include <cstddef>
#include <cstdlib>
#include <future>
#include <iostream>
#include <map>
#include <thread>
#include <vector>

int main(int argc, char* argv[]) {
    const int threads = argc > 1 ? std::atoi(argv[1]) : 3;
    const int tasks = argc > 2 ? std::atoi(argv[2]) : 9;
    if (threads <= 0 || tasks < 0) {
        std::cerr << "usage: " << argv[0] << " [threads > 0] [tasks >= 0]\n";
        return 2;
    }
    using namespace std::chrono;

    const auto start = steady_clock::now();
    std::vector<std::future<std::thread::id>> results;
    {
        threadpool::ThreadPool pool(static_cast<std::size_t>(threads));
        std::cout << "pool started with " << pool.size() << " workers\n";

        for (int t = 0; t < tasks; ++t) {
            results.push_back(pool.submit([] {
                std::this_thread::sleep_for(milliseconds(50));
                return std::this_thread::get_id();
            }));
        }
        std::cout << "submitted " << tasks << " tasks (submit returned at once: "
                  << duration_cast<milliseconds>(steady_clock::now() - start).count()
                  << " ms)\n";
    } // ~ThreadPool: shutdown() runs the queued tasks, then joins
    const auto elapsed = duration_cast<milliseconds>(steady_clock::now() - start).count();

    // Give each thread id a small number, in order of first appearance.
    std::map<std::thread::id, int> worker_number;
    std::cout << "\ntask | worker\n";
    for (std::size_t t = 0; t < results.size(); ++t) {
        const auto id = results[t].get(); // ready: the pool already finished
        const auto [it, inserted] =
            worker_number.emplace(id, static_cast<int>(worker_number.size()));
        (void)inserted;
        std::cout << "  " << t << "  |   " << it->second << "\n";
    }

    const auto rounds = (tasks + threads - 1) / threads;
    std::cout << "\ndistinct workers used: " << worker_number.size() << " (pool size " << threads
              << ")\n"
              << "elapsed: " << elapsed << " ms (serial would be ~" << tasks * 50
              << " ms; " << threads << " in parallel ~" << rounds * 50 << " ms)\n"
              << "pool destroyed: every worker joined\n";

    const bool ok = worker_number.size() <= static_cast<std::size_t>(threads);
    return ok ? 0 : 1;
}
