#pragma once

// ThreadPool: N worker threads that run submitted tasks, built on
// Week 2's ThreadSafeQueue.
//
// Day 1 (interface): the constructor starts N threads; submit(f, args...)
//   queues f(args...) and returns a std::future for its result.
// Day 2 (workers): each worker is one loop, `while (auto task = pop())
//   run it`. pop() blocks while there's nothing to do and returns nullopt
//   once the queue is closed and drained: that's the worker's signal to
//   exit. No extra flag needed.
// Day 3 (results): submit wraps the call in a std::packaged_task, which
//   stores the return value (or the exception) in the future's shared
//   state. The queue holds std::function<void()>, so tasks with different
//   return types fit in one queue; the packaged_task is held by a
//   shared_ptr because std::function needs a copyable callable and
//   packaged_task is move-only.
// Day 5 (shutdown): shutdown() closes the queue and joins every worker.
//   Tasks already queued still run (their futures get a value), new
//   submits throw. The destructor calls it, so a pool never leaves
//   running threads behind.
//
// Don't call shutdown() (or destroy the pool) from inside one of its own
// tasks: the worker would wait to join itself.

#include "concurrency/ThreadSafeQueue.hpp"

#include <cstddef>
#include <functional>
#include <future>
#include <memory>
#include <mutex>
#include <stdexcept>
#include <thread>
#include <tuple>
#include <type_traits>
#include <utility>
#include <vector>

namespace threadpool {

class ThreadPool {
public:
    // Threads used when the constructor gets 0: one per hardware thread.
    // hardware_concurrency() may return 0 ("unknown"), hence the fallback.
    static std::size_t default_thread_count() noexcept {
        const unsigned hw = std::thread::hardware_concurrency();
        return hw == 0 ? 2 : static_cast<std::size_t>(hw);
    }

    // Starts `threads` workers (0 = default_thread_count()). They sleep in
    // pop() until there is work.
    explicit ThreadPool(std::size_t threads = 0) {
        const std::size_t count = threads == 0 ? default_thread_count() : threads;
        workers_.reserve(count);
        try {
            for (std::size_t i = 0; i < count; ++i) {
                workers_.emplace_back([this] { worker_loop(); });
            }
        } catch (...) {
            // Creating a thread can throw (std::system_error). The
            // destructor won't run for a half-built object, so stop the
            // workers already started here; otherwise their std::thread
            // destructors would call std::terminate.
            shutdown();
            throw;
        }
    }

    // Waits for every queued task, then for the workers (see shutdown()).
    ~ThreadPool() { shutdown(); }

    // The workers capture `this`: copying or moving the pool would leave
    // them pointing at the wrong object.
    ThreadPool(const ThreadPool&) = delete;
    ThreadPool& operator=(const ThreadPool&) = delete;

    // Queues f(args...) and returns a future for its result. Arguments are
    // copied or moved into the task (like std::thread); pass std::ref(x)
    // to pass by reference. If the task throws, future.get() rethrows it.
    // Throws std::runtime_error if the pool was already shut down.
    template <typename F, typename... Args>
    auto submit(F&& f, Args&&... args)
        -> std::future<std::invoke_result_t<std::decay_t<F>, std::decay_t<Args>...>> {
        using R = std::invoke_result_t<std::decay_t<F>, std::decay_t<Args>...>;

        // Bind the call: the function and a tuple of its arguments,
        // stored by value. std::apply unpacks the tuple when it runs.
        auto bound = [fn = std::forward<F>(f),
                      tuple = std::make_tuple(std::forward<Args>(args)...)]() mutable -> R {
            return std::apply(std::move(fn), std::move(tuple));
        };

        auto task = std::make_shared<std::packaged_task<R()>>(std::move(bound));
        std::future<R> result = task->get_future();

        // The queue stores std::function<void()>: the return value doesn't
        // go through the queue, it goes into the future's shared state.
        if (!tasks_.push([task] { (*task)(); })) {
            throw std::runtime_error("ThreadPool::submit: the pool is shut down");
        }
        return result;
    }

    // Stops accepting tasks, lets the workers finish everything already
    // queued, and joins them. Blocks until then. Safe to call more than
    // once, and from several threads (the mutex makes the second caller
    // wait for the first, then it finds nothing left to join).
    void shutdown() {
        std::lock_guard<std::mutex> lock(shutdown_mutex_);
        tasks_.close(); // workers' pop() returns nullopt once drained
        for (std::thread& worker : workers_) {
            if (worker.joinable()) {
                worker.join();
            }
        }
    }

    [[nodiscard]] std::size_t size() const noexcept { return workers_.size(); }

private:
    // The whole life of a worker: run tasks until the queue is closed
    // and empty. packaged_task catches the task's exceptions into its
    // future, so nothing escapes here and one failing task can't kill
    // the worker.
    void worker_loop() {
        while (auto task = tasks_.pop()) {
            (*task)();
        }
    }

    // Declared before workers_: members are destroyed in reverse order,
    // so the queue outlives the threads that use it (the destructor
    // joins them first anyway).
    concurrency::ThreadSafeQueue<std::function<void()>> tasks_;
    std::mutex shutdown_mutex_;
    std::vector<std::thread> workers_;
};

} // namespace threadpool
