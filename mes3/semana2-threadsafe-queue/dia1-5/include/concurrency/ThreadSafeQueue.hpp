#pragma once

// ThreadSafeQueue<T>: an unbounded FIFO queue shared by any number of
// producer and consumer threads.
//
// Day 2 (interface): push, blocking pop, try_pop, empty. pop and try_pop
//   return std::optional<T> instead of std::queue's front() + pop(),
//   because between those two calls another thread could pop the item
//   you just looked at. One call = one step.
// Day 3 (implementation): one std::mutex protects the deque; one
//   std::condition_variable wakes consumers. There's no capacity, so
//   push() never waits and producers need no condition variable (unlike
//   Week 1's bounded BlockingQueue).
// Day 5 (shutdown): close(). After it, push() refuses new items, pop()
//   returns the items still queued and then std::nullopt, and every
//   thread blocked in pop() wakes up. That's how consumers stop without
//   anyone getting stuck.
//
// Lifetime: destroying the queue while a thread is still inside pop() is
// undefined behavior (it would wait on a destroyed condition variable).
// The owner must close() it and join the threads that use it first.

#include <condition_variable>
#include <cstddef>
#include <deque>
#include <mutex>
#include <optional>
#include <utility>

namespace concurrency {

template <typename T>
class ThreadSafeQueue {
public:
    ThreadSafeQueue() = default;

    // Owns a mutex, and threads may be waiting on it: neither copying nor
    // moving makes sense. Share it by reference.
    ThreadSafeQueue(const ThreadSafeQueue&) = delete;
    ThreadSafeQueue& operator=(const ThreadSafeQueue&) = delete;

    // Adds an item at the back. Never blocks (no capacity limit).
    // Returns false, without adding it, if the queue is closed.
    bool push(T value) {
        {
            std::lock_guard<std::mutex> lock(mutex_);
            if (closed_) {
                return false;
            }
            items_.push_back(std::move(value));
        }
        // Notify after unlocking: the consumer we wake can take the mutex
        // right away instead of blocking on it again. One item, so one
        // consumer is enough.
        not_empty_.notify_one();
        return true;
    }

    // Blocks while the queue is empty and open. Returns the oldest item,
    // or std::nullopt once the queue is closed AND empty: closing doesn't
    // throw away what was already pushed.
    std::optional<T> pop() {
        std::unique_lock<std::mutex> lock(mutex_);
        // wait(lock, pred) == while (!pred()) wait(lock): it re-checks
        // after every wakeup, spurious ones included, and after losing
        // the race for an item to another consumer.
        not_empty_.wait(lock, [this] { return closed_ || !items_.empty(); });
        if (items_.empty()) {
            return std::nullopt; // closed and drained
        }
        std::optional<T> value(std::move(items_.front()));
        items_.pop_front();
        return value;
    }

    // Never blocks. Returns the oldest item, or std::nullopt if the queue
    // is empty right now (closed or not).
    std::optional<T> try_pop() {
        std::lock_guard<std::mutex> lock(mutex_);
        if (items_.empty()) {
            return std::nullopt;
        }
        std::optional<T> value(std::move(items_.front()));
        items_.pop_front();
        return value;
    }

    // Day 5. No more pushes; wakes EVERY thread blocked in pop()
    // (notify_all: with notify_one, only one consumer would see closed_
    // and the rest would sleep forever). Calling it twice is harmless.
    //
    // closed_ is written under the mutex even though it's a single bool:
    // a consumer checks the predicate and goes to sleep while holding the
    // mutex, so it can't miss the change. With an unlocked write (or a
    // std::atomic<bool> without the mutex), close() could run between the
    // consumer's check and its sleep, and the notify would be lost.
    void close() {
        {
            std::lock_guard<std::mutex> lock(mutex_);
            closed_ = true;
        }
        not_empty_.notify_all();
    }

    // Snapshots: by the time the caller reads them, another thread may
    // have changed the queue. Fine for logs and tests. Not for decisions:
    // `if (!q.empty()) q.pop()` can block (someone else took the item);
    // use try_pop() instead.
    [[nodiscard]] bool empty() const {
        std::lock_guard<std::mutex> lock(mutex_);
        return items_.empty();
    }

    [[nodiscard]] std::size_t size() const {
        std::lock_guard<std::mutex> lock(mutex_);
        return items_.size();
    }

    [[nodiscard]] bool closed() const {
        std::lock_guard<std::mutex> lock(mutex_);
        return closed_;
    }

private:
    mutable std::mutex mutex_; // mutable: the const snapshots lock it too
    std::condition_variable not_empty_;
    std::deque<T> items_;
    bool closed_ = false;
};

} // namespace concurrency
