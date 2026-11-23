#pragma once

// Days 4-5: BlockingQueue<T>, the shared queue between producers and
// consumers.
//
// - Bounded: push() blocks while the queue is full, so a fast producer
//   can't fill memory faster than consumers drain it (backpressure).
// - pop() blocks while the queue is empty.
// - close() is how producers say "no more items". After it, push()
//   refuses new items, and pop() keeps returning the items still queued,
//   then std::nullopt. That's how every consumer knows it can stop.
//
// One mutex protects all the state (items_, closed_). Two condition
// variables, one per thing a thread can wait for:
//   not_empty_: consumers wait on it ("there's something to pop").
//   not_full_:  producers wait on it ("there's room to push").
//
// The Day 4 version (one producer, one consumer) already used `wait`
// with a predicate and `notify_all` in close(); that is exactly what
// lets Day 5 use it, unchanged, with many producers and consumers. The
// README explains why.

#include <condition_variable>
#include <cstddef>
#include <deque>
#include <mutex>
#include <optional>
#include <stdexcept>
#include <utility>

namespace concurrency {

template <typename T>
class BlockingQueue {
public:
    explicit BlockingQueue(std::size_t capacity) : capacity_(capacity) {
        if (capacity_ == 0) {
            // With capacity 0, push() could never succeed: every producer
            // would wait forever.
            throw std::invalid_argument("BlockingQueue: capacity must be > 0");
        }
    }

    // A queue owns a mutex and threads may be waiting on it: copying or
    // moving it doesn't make sense. Share it by reference instead.
    BlockingQueue(const BlockingQueue&) = delete;
    BlockingQueue& operator=(const BlockingQueue&) = delete;

    // Blocks while the queue is full. Returns false, without adding the
    // item, if the queue is closed (before or while waiting).
    bool push(T value) {
        std::unique_lock<std::mutex> lock(mutex_);
        // wait(lock, pred) == while (!pred()) wait(lock);
        // It re-checks after every wakeup, spurious ones included.
        not_full_.wait(lock, [this] { return closed_ || items_.size() < capacity_; });
        if (closed_) {
            return false;
        }
        items_.push_back(std::move(value));
        // Unlock before notifying: the consumer we wake can take the
        // mutex right away instead of blocking on it again.
        lock.unlock();
        not_empty_.notify_one();
        return true;
    }

    // Blocks while the queue is empty and open. Returns the oldest item,
    // or std::nullopt once the queue is closed AND empty: closing doesn't
    // throw away what producers already pushed.
    std::optional<T> pop() {
        std::unique_lock<std::mutex> lock(mutex_);
        not_empty_.wait(lock, [this] { return closed_ || !items_.empty(); });
        if (items_.empty()) {
            return std::nullopt; // closed and drained
        }
        T value = std::move(items_.front());
        items_.pop_front();
        lock.unlock();
        not_full_.notify_one();
        return value;
    }

    // No more pushes. Wakes every waiting thread (notify_all, not
    // notify_one): all blocked consumers must see closed_ and return,
    // and all blocked producers must give up. Calling it twice is fine.
    void close() {
        {
            std::lock_guard<std::mutex> lock(mutex_);
            closed_ = true;
        }
        not_empty_.notify_all();
        not_full_.notify_all();
    }

    // Snapshots: by the time the caller reads them, another thread may
    // already have changed the queue. Fine for logs and tests, not for
    // decisions like "if (!empty()) pop()" (that's a race; pop() alone
    // is the safe way).
    std::size_t size() const {
        std::lock_guard<std::mutex> lock(mutex_);
        return items_.size();
    }

    bool closed() const {
        std::lock_guard<std::mutex> lock(mutex_);
        return closed_;
    }

    std::size_t capacity() const noexcept { return capacity_; }

private:
    mutable std::mutex mutex_; // mutable: size()/closed() lock it too
    std::condition_variable not_empty_;
    std::condition_variable not_full_;
    std::deque<T> items_;
    const std::size_t capacity_;
    bool closed_ = false;
};

} // namespace concurrency
