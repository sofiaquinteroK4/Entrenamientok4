#pragma once

// =====================================================================
// Month 2, Week 3: RingBuffer<T, N, Policy> — a fixed-capacity FIFO.
// =====================================================================
//
// A queue (first in, first out) that holds at most N elements, with N
// fixed at compile time: no heap allocation of its own, and its size is
// known to the compiler (sizeof(RingBuffer<T, N>) grows with N).
//
// The slots form a circle. `head_` is the slot of the oldest element;
// the next free slot is `size_` positions after it. Both wrap around
// with `% N`, so after the last slot comes slot 0 again:
//
//   N = 4, after push 1..4, pop, pop, push 5, push 6:
//
//     slot:   [0] [1] [2] [3]
//     value:   5   6   3   4        head_ = 2 (oldest is 3), size_ = 4
//     order (oldest -> newest): 3 4 5 6
//
// Why head_ + size_ and not two indices (read, write): with two indices,
// read == write means both "empty" and "full", and an extra flag or a
// wasted slot is needed to tell them apart. A count has no ambiguity:
// empty is size_ == 0, full is size_ == N.
//
// Overflow policy (what push() does when full) is a template parameter,
// chosen at compile time:
// - OverflowPolicy::reject (default): the new element is not stored,
//   and push() returns PushResult::rejected. The caller's object isn't
//   touched, not even moved from.
// - OverflowPolicy::overwrite_oldest: the oldest element is replaced,
//   and push() returns PushResult::overwrote_oldest.
//
// Storage: std::array<std::optional<T>, N>. Each slot is empty until an
// element is pushed into it, and pop() really destroys the element
// (an object owning a file or memory releases it right away). T needs
// no default constructor. The cost is one bool per slot.
//
// Copy and move are written by hand (Week 4). Week 3 used the generated
// ones (Rule of 0), and Week 4's tests showed three problems with them,
// because they work slot by slot on the array (see README, Day 5):
// - a moved-from buffer kept its size, full of moved-from elements;
// - self-move-assignment emptied every std::string (on libc++), while
//   size() still said they were there;
// - a copy assignment that threw halfway left head_/size_ describing
//   slots that had already been emptied (undefined behavior on access).
// Now a moved-from buffer is empty, self-assignment is a no-op, and copy
// assignment has the strong guarantee (if T's move doesn't throw).
//
// Error policy, same as Stack<T> (Weeks 1-2): front(), back(), pop() on
// an empty buffer and at() out of range throw std::out_of_range.

#include <array>
#include <cstddef>   // std::size_t
#include <optional>
#include <stdexcept> // std::out_of_range
#include <type_traits>
#include <utility>   // std::forward, std::move

namespace ringbuffer {

enum class OverflowPolicy {
    reject,           // full: the new element is discarded
    overwrite_oldest, // full: the oldest element is discarded
};

enum class PushResult {
    stored,           // there was room
    rejected,         // full, reject policy: the new element was NOT stored
    overwrote_oldest, // full, overwrite policy: the oldest was replaced
};

template <typename T, std::size_t N, OverflowPolicy Policy = OverflowPolicy::reject>
class RingBuffer {
    static_assert(N > 0, "RingBuffer needs a capacity of at least 1");

public:
    using value_type = T;
    using size_type = std::size_t;
    using reference = T&;
    using const_reference = const T&;

    static constexpr OverflowPolicy policy = Policy;

    RingBuffer() = default;
    ~RingBuffer() = default;

    // Copies the elements one by one into slots 0, 1, 2...: the copy is
    // "unwrapped" (head_ == 0), which doesn't change what it compares
    // equal to. If a copy throws, the slots built so far are destroyed
    // with the half-built object.
    RingBuffer(const RingBuffer& other) { append_all_from(other); }

    // Moves the elements one by one (O(size)), then empties `other`: a
    // moved-from buffer is empty, the single "nothing here" state, like
    // ImageBuffer in Month 1.
    RingBuffer(RingBuffer&& other) noexcept(std::is_nothrow_move_constructible_v<T>) {
        append_all_from(std::move(other));
        other.clear();
    }

    // Copy, then move the copy in. If copying throws, *this hasn't been
    // touched yet (strong guarantee); the move afterwards doesn't throw
    // when T's move constructor doesn't.
    RingBuffer& operator=(const RingBuffer& other) {
        if (this != &other) {
            RingBuffer copy(other);
            *this = std::move(copy);
        }
        return *this;
    }

    // The self-move check is required here: without it, clear() would
    // destroy the elements before they're moved, and `a = std::move(a)`
    // would empty `a`.
    RingBuffer& operator=(RingBuffer&& other) noexcept(std::is_nothrow_move_constructible_v<T>) {
        if (this != &other) {
            clear();
            append_all_from(std::move(other));
            other.clear();
        }
        return *this;
    }

    // static and constexpr: the capacity is part of the type, so it's
    // known without an object, at compile time.
    [[nodiscard]] static constexpr size_type capacity() noexcept { return N; }

    // Adds at the back (newest end). Not [[nodiscard]]: with the
    // overwrite policy, ignoring the result is the normal use (a log
    // that keeps the latest N entries). See README, Day 3.
    PushResult push(const T& value) { return push_impl(value); }
    PushResult push(T&& value) { return push_impl(std::move(value)); }

    // Removes the oldest element (the front) and destroys it. Returns
    // void for the same reason as Stack::pop(): read it with front()
    // first.
    void pop() {
        throw_if_empty("RingBuffer::pop() on an empty buffer");
        slots_[head_].reset();
        head_ = advance(head_, 1);
        --size_;
    }

    // The oldest element: the next one pop() removes.
    [[nodiscard]] reference front() {
        throw_if_empty("RingBuffer::front() on an empty buffer");
        return *slots_[head_];
    }
    [[nodiscard]] const_reference front() const {
        throw_if_empty("RingBuffer::front() on an empty buffer");
        return *slots_[head_];
    }

    // The newest element: the last one pushed.
    [[nodiscard]] reference back() {
        throw_if_empty("RingBuffer::back() on an empty buffer");
        return *slots_[advance(head_, size_ - 1)];
    }
    [[nodiscard]] const_reference back() const {
        throw_if_empty("RingBuffer::back() on an empty buffer");
        return *slots_[advance(head_, size_ - 1)];
    }

    // The i-th element counting from the oldest (at(0) == front(),
    // at(size() - 1) == back()), wherever it physically is.
    [[nodiscard]] reference at(size_type i) {
        throw_if_out_of_range(i);
        return *slots_[advance(head_, i)];
    }
    [[nodiscard]] const_reference at(size_type i) const {
        throw_if_out_of_range(i);
        return *slots_[advance(head_, i)];
    }

    [[nodiscard]] bool empty() const noexcept { return size_ == 0; }
    [[nodiscard]] bool full() const noexcept { return size_ == N; }
    [[nodiscard]] size_type size() const noexcept { return size_; }

    // Destroys every element; the buffer can be used again.
    void clear() noexcept {
        for (auto& slot : slots_) {
            slot.reset();
        }
        head_ = 0;
        size_ = 0;
    }

    // Same elements in the same order, oldest to newest. Compares the
    // logical contents, not the slots: two buffers holding 1 2 3 are
    // equal even if they wrapped around differently (different head_).
    // Only instantiated if used, so T needs operator== only then.
    [[nodiscard]] friend bool operator==(const RingBuffer& a, const RingBuffer& b) {
        if (a.size_ != b.size_) {
            return false;
        }
        for (size_type i = 0; i < a.size_; ++i) {
            if (!(a.at(i) == b.at(i))) {
                return false;
            }
        }
        return true;
    }
    [[nodiscard]] friend bool operator!=(const RingBuffer& a, const RingBuffer& b) {
        return !(a == b);
    }

private:
    // `U&&` with a deduced U is a forwarding reference (Week 1, Day 1):
    // const T& from push(const T&), T&& from push(T&&). std::forward
    // keeps that, so one function copies or moves as appropriate.
    template <typename U>
    PushResult push_impl(U&& value) {
        if (full()) {
            if constexpr (Policy == OverflowPolicy::reject) {
                return PushResult::rejected; // `value` is never touched
            } else {
                // Full, so the next free slot is head_ itself: the oldest
                // element. Assign over it (T must be assignable for this
                // policy only) and move head_ to the new oldest. If the
                // assignment throws, head_ and size_ are unchanged.
                *slots_[head_] = std::forward<U>(value);
                head_ = advance(head_, 1);
                return PushResult::overwrote_oldest;
            }
        }
        // emplace() constructs in the empty slot. If T's constructor
        // throws, the slot stays empty and size_ isn't incremented: the
        // buffer is exactly as before (strong guarantee).
        slots_[advance(head_, size_)].emplace(std::forward<U>(value));
        ++size_;
        return PushResult::stored;
    }

    // Appends every element of `other`, oldest first, into an empty
    // *this: copied if `other` is an lvalue, moved if it's an rvalue.
    // size_ grows after each element, so if one throws, size_ still
    // counts exactly the slots that hold an element.
    template <typename Other>
    void append_all_from(Other&& other) {
        for (size_type i = 0; i < other.size_; ++i) {
            auto& element = *other.slots_[advance(other.head_, i)];
            if constexpr (std::is_lvalue_reference_v<Other>) {
                slots_[size_].emplace(element);            // copy
            } else {
                slots_[size_].emplace(std::move(element)); // move
            }
            ++size_;
        }
    }

    // The slot `steps` positions after `index`, wrapping around. N is a
    // compile-time constant, so when it's a power of 2 the compiler can
    // turn `% N` into a bit mask by itself.
    static constexpr size_type advance(size_type index, size_type steps) noexcept {
        return (index + steps) % N;
    }

    void throw_if_empty(const char* message) const {
        if (size_ == 0) {
            throw std::out_of_range(message);
        }
    }

    void throw_if_out_of_range(size_type i) const {
        if (i >= size_) {
            throw std::out_of_range("RingBuffer::at() index out of range");
        }
    }

    std::array<std::optional<T>, N> slots_{};
    size_type head_ = 0; // slot of the oldest element
    size_type size_ = 0; // number of elements, 0..N
};

} // namespace ringbuffer
