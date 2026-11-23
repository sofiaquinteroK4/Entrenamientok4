// RingBuffer with different element types, and the consequences of
// storing std::optional<T> slots: no default constructor needed, and
// pop() destroys the element right away.

#include "ringbuffer/RingBuffer.hpp"

#include <gtest/gtest.h>

#include <memory>
#include <stdexcept>
#include <string>
#include <type_traits>
#include <utility>

using ringbuffer::OverflowPolicy;
using ringbuffer::PushResult;
using ringbuffer::RingBuffer;

namespace {

TEST(RingBufferTypes, StdString) {
    RingBuffer<std::string, 2> buffer;
    std::string word(40, 'x'); // owns heap memory

    (void)buffer.push(word);            // copied
    (void)buffer.push(std::string("y")); // moved

    EXPECT_EQ(word, std::string(40, 'x')); // an lvalue is copied, not moved from
    EXPECT_EQ(buffer.front(), word);
    EXPECT_EQ(buffer.back(), "y");
}

TEST(RingBufferTypes, MoveOnlyType) {
    RingBuffer<std::unique_ptr<int>, 2> buffer;
    auto owner = std::make_unique<int>(42);
    int* raw = owner.get();

    EXPECT_EQ(buffer.push(std::move(owner)), PushResult::stored);

    EXPECT_EQ(owner, nullptr);
    EXPECT_EQ(buffer.front().get(), raw);
    auto back_out = std::move(buffer.front()); // take it out, then pop
    buffer.pop();
    EXPECT_EQ(*back_out, 42);
}

// No default constructor: std::array<T, N> couldn't hold it, an array
// of std::optional<T> can (every slot starts empty).
struct NoDefault {
    explicit NoDefault(int v) : value(v) {}
    int value;
};
static_assert(!std::is_default_constructible_v<NoDefault>);

TEST(RingBufferTypes, TypeWithoutDefaultConstructor) {
    RingBuffer<NoDefault, 3> buffer;

    (void)buffer.push(NoDefault(1));
    (void)buffer.push(NoDefault(2));

    EXPECT_EQ(buffer.front().value, 1);
    EXPECT_EQ(buffer.back().value, 2);
}

// Counts live objects, to check when elements are destroyed.
struct Counted {
    static inline int alive = 0;
    explicit Counted(int v) : value(v) { ++alive; }
    Counted(const Counted& other) : value(other.value) { ++alive; }
    Counted& operator=(const Counted&) = default;
    ~Counted() { --alive; }
    int value;
};

TEST(RingBufferTypes, PopDestroysTheElement) {
    Counted::alive = 0;
    RingBuffer<Counted, 4> buffer;
    (void)buffer.push(Counted(1));
    (void)buffer.push(Counted(2));
    ASSERT_EQ(Counted::alive, 2); // the temporaries are already gone

    buffer.pop();

    // Destroyed at pop(), not kept alive until its slot is reused.
    EXPECT_EQ(Counted::alive, 1);
}

TEST(RingBufferTypes, ClearAndDestructorDestroyEverything) {
    Counted::alive = 0;
    {
        RingBuffer<Counted, 4> buffer;
        (void)buffer.push(Counted(1));
        (void)buffer.push(Counted(2));
        buffer.clear();
        EXPECT_EQ(Counted::alive, 0);

        (void)buffer.push(Counted(3));
        (void)buffer.push(Counted(4));
        EXPECT_EQ(Counted::alive, 2);
    }
    EXPECT_EQ(Counted::alive, 0); // the buffer's destructor freed the rest
}

TEST(RingBufferTypes, EmptyBufferConstructsNoElements) {
    Counted::alive = 0;

    RingBuffer<Counted, 100> buffer;

    EXPECT_EQ(Counted::alive, 0); // 100 slots, 0 objects
    EXPECT_TRUE(buffer.empty());
}

// A type whose constructor can throw, to check that a failed push()
// leaves the buffer as it was (strong guarantee).
struct ThrowsOnCopy {
    static inline bool fail = false;
    explicit ThrowsOnCopy(int v) : value(v) {}
    ThrowsOnCopy(const ThrowsOnCopy& other) : value(other.value) {
        if (fail) {
            throw std::runtime_error("copy failed");
        }
    }
    ThrowsOnCopy& operator=(const ThrowsOnCopy&) = default;
    int value;
};

TEST(RingBufferTypes, ThrowingPushLeavesTheBufferUnchanged) {
    RingBuffer<ThrowsOnCopy, 3> buffer;
    ThrowsOnCopy::fail = false;
    (void)buffer.push(ThrowsOnCopy(1));
    ThrowsOnCopy item(2);

    ThrowsOnCopy::fail = true;
    EXPECT_THROW((void)buffer.push(item), std::runtime_error);
    ThrowsOnCopy::fail = false;

    EXPECT_EQ(buffer.size(), 1u);
    EXPECT_EQ(buffer.back().value, 1);
    EXPECT_EQ(buffer.push(item), PushResult::stored); // and it still works
    EXPECT_EQ(buffer.back().value, 2);
}

TEST(RingBufferTypes, SizeOfGrowsWithNNotWithElements) {
    // No heap: the slots are inside the object itself.
    EXPECT_GT(sizeof(RingBuffer<int, 64>), 64 * sizeof(int));
    EXPECT_LT(sizeof(RingBuffer<int, 4>), sizeof(RingBuffer<int, 64>));
}

// --- Week 4 ----------------------------------------------------------

// Throws on the k-th copy from now, to make a copy fail halfway.
struct FailsOnNthCopy {
    static inline int copies_left = -1; // -1: never fail
    explicit FailsOnNthCopy(int v) : value(v) {}
    FailsOnNthCopy(const FailsOnNthCopy& other) : value(other.value) {
        if (copies_left == 0) {
            throw std::runtime_error("copy failed");
        }
        if (copies_left > 0) {
            --copies_left;
        }
    }
    FailsOnNthCopy(FailsOnNthCopy&&) noexcept = default;
    FailsOnNthCopy& operator=(const FailsOnNthCopy& other) {
        FailsOnNthCopy tmp(other); // same failure point as the constructor
        value = tmp.value;
        return *this;
    }
    FailsOnNthCopy& operator=(FailsOnNthCopy&&) noexcept = default;
    friend bool operator==(const FailsOnNthCopy& a, const FailsOnNthCopy& b) {
        return a.value == b.value;
    }
    int value;
};

TEST(RingBufferTypes, CopyAssignmentThatThrowsLeavesTheTargetUnchanged) {
    // The target has 2 elements, the source 3. The 2nd element copy
    // throws. The target must still hold its own 2 elements, all
    // readable (strong guarantee), not a mix of both.
    FailsOnNthCopy::copies_left = -1;
    RingBuffer<FailsOnNthCopy, 4> target;
    (void)target.push(FailsOnNthCopy(1));
    (void)target.push(FailsOnNthCopy(2));
    RingBuffer<FailsOnNthCopy, 4> source;
    (void)source.push(FailsOnNthCopy(-1)); // wraps source, so its slots
    source.pop();                          // don't line up with target's
    for (int v = 10; v <= 30; v += 10) {
        (void)source.push(FailsOnNthCopy(v));
    }
    const RingBuffer<FailsOnNthCopy, 4> before = target;

    FailsOnNthCopy::copies_left = 1; // the 1st copy works, the 2nd throws
    EXPECT_THROW(target = source, std::runtime_error);
    FailsOnNthCopy::copies_left = -1;

    ASSERT_EQ(target.size(), 2u);
    EXPECT_TRUE(target == before);
    EXPECT_EQ(target.front().value, 1);
    EXPECT_EQ(target.back().value, 2);
}

} // namespace
