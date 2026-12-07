// Day 4: simple tasks, checked results.
//
//   ./demo_dia4_sums [threads] [n] [chunks]   (default 4 10000000 16)
//
// Two checks, exit code 0 only if both pass:
//   1. Sum of 1..n split into `chunks` tasks. Each task sums its own
//      range of a shared, read-only vector and returns the partial sum;
//      main adds the futures. Compared with std::accumulate on one
//      thread and with the formula n(n+1)/2.
//   2. 1000 tiny tasks, task i returns i*i. Every future must return its
//      own value (no mix-ups between futures), and the total must match
//      the formula sum of i^2 = (n-1)n(2n-1)/6 for i in [0, n).

#include "threadpool/ThreadPool.hpp"

#include <chrono>
#include <cstddef>
#include <cstdlib>
#include <future>
#include <iostream>
#include <numeric>
#include <vector>

namespace {

using Clock = std::chrono::steady_clock;

long long ms_since(Clock::time_point start) {
    return static_cast<long long>(
        std::chrono::duration_cast<std::chrono::milliseconds>(Clock::now() - start).count());
}

} // namespace

int main(int argc, char* argv[]) {
    const long long threads = argc > 1 ? std::atoll(argv[1]) : 4;
    const long long n = argc > 2 ? std::atoll(argv[2]) : 10000000;
    const long long chunks = argc > 3 ? std::atoll(argv[3]) : 16;
    if (threads <= 0 || n <= 0 || chunks <= 0) {
        std::cerr << "usage: " << argv[0] << " [threads > 0] [n > 0] [chunks > 0]\n";
        return 2;
    }

    threadpool::ThreadPool pool(static_cast<std::size_t>(threads));

    // --- 1. Chunked sum ------------------------------------------------------
    std::vector<long long> numbers(static_cast<std::size_t>(n));
    std::iota(numbers.begin(), numbers.end(), 1LL);
    const long long formula = n * (n + 1) / 2;

    auto t0 = Clock::now();
    const long long serial = std::accumulate(numbers.begin(), numbers.end(), 0LL);
    const long long serial_ms = ms_since(t0);

    // Chunk c covers [begin, end). The last one absorbs the remainder.
    // Tasks only READ `numbers`, and nobody writes it while they run, so
    // sharing it needs no mutex. Each result travels back in its future.
    t0 = Clock::now();
    const auto size = numbers.size();
    const auto per_chunk = size / static_cast<std::size_t>(chunks);
    std::vector<std::future<long long>> partials;
    for (std::size_t c = 0; c < static_cast<std::size_t>(chunks); ++c) {
        const std::size_t begin = c * per_chunk;
        const std::size_t end = c + 1 == static_cast<std::size_t>(chunks) ? size : begin + per_chunk;
        partials.push_back(pool.submit([&numbers, begin, end] {
            return std::accumulate(numbers.begin() + static_cast<std::ptrdiff_t>(begin),
                                   numbers.begin() + static_cast<std::ptrdiff_t>(end), 0LL);
        }));
    }
    long long parallel = 0;
    for (auto& f : partials) parallel += f.get();
    const long long parallel_ms = ms_since(t0);

    const bool sum_ok = parallel == formula && serial == formula;
    std::cout << "1. sum of 1.." << n << " in " << chunks << " tasks on " << threads
              << " threads\n"
              << "   formula n(n+1)/2: " << formula << "\n"
              << "   std::accumulate:  " << serial << "  (" << serial_ms << " ms)\n"
              << "   pool:             " << parallel << "  (" << parallel_ms << " ms)"
              << (sum_ok ? "  OK" : "  FAIL") << "\n\n";

    // --- 2. Many tiny tasks ----------------------------------------------------
    constexpr long long kTasks = 1000;
    std::vector<std::future<long long>> squares;
    for (long long i = 0; i < kTasks; ++i) {
        squares.push_back(pool.submit([](long long x) { return x * x; }, i));
    }
    long long total = 0;
    long long wrong = 0;
    for (long long i = 0; i < kTasks; ++i) {
        const long long value = squares[static_cast<std::size_t>(i)].get();
        if (value != i * i) ++wrong; // future i must hold task i's result
        total += value;
    }
    const long long expected = (kTasks - 1) * kTasks * (2 * kTasks - 1) / 6;
    const bool squares_ok = wrong == 0 && total == expected;
    std::cout << "2. " << kTasks << " tasks, task i returns i*i\n"
              << "   futures with the wrong value: " << wrong << "\n"
              << "   total: " << total << " (expected " << expected << ")"
              << (squares_ok ? "  OK" : "  FAIL") << "\n";

    return sum_ok && squares_ok ? 0 : 1;
}
