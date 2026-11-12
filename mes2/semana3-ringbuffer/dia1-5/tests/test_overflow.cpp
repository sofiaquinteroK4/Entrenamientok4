// Day 3: what push() does when the buffer is full, for each policy.

#include "ringbuffer/RingBuffer.hpp"

#include <gtest/gtest.h>

#include <cstddef>
#include <memory>
#include <string>
#include <type_traits>
#include <utility>

using ringbuffer::OverflowPolicy;
using ringbuffer::PushResult;
using ringbuffer::RingBuffer;

namespace {

template <typename T, std::size_t N>
using Overwriting = RingBuffer<T, N, OverflowPolicy::overwrite_oldest>;

// Two policies, two different types: they can't be mixed by accident.
static_assert(!std::is_same_v<RingBuffer<int, 4>, Overwriting<int, 4>>);

// --- Reject (the default) ----------------------------------------------

TEST(RingBufferReject, PushOnFullIsRejected) {
    RingBuffer<int, 2> buffer;
    (void)buffer.push(1);
    (void)buffer.push(2);

    EXPECT_EQ(buffer.push(3), PushResult::rejected);
}

TEST(RingBufferReject, RejectedPushChangesNothing) {
    RingBuffer<int, 3> buffer;
    for (int i = 1; i <= 3; ++i) {
        (void)buffer.push(i);
    }
    const RingBuffer<int, 3> before = buffer;

    (void)buffer.push(4);
    (void)buffer.push(5);

    EXPECT_TRUE(buffer == before); // same 1 2 3, in the same order
    EXPECT_EQ(buffer.front(), 1);
    EXPECT_EQ(buffer.back(), 3);
}

TEST(RingBufferReject, RejectedRvalueIsNotMovedFrom) {
    // push(std::move(x)) on a full buffer: x is rejected, and the caller
    // still has it. Important for move-only types: nothing is lost.
    RingBuffer<std::unique_ptr<int>, 1> buffer;
    (void)buffer.push(std::make_unique<int>(1));
    auto keep = std::make_unique<int>(2);

    EXPECT_EQ(buffer.push(std::move(keep)), PushResult::rejected);

    ASSERT_NE(keep, nullptr); // still owns its int
    EXPECT_EQ(*keep, 2);
    EXPECT_EQ(*buffer.front(), 1);
}

TEST(RingBufferReject, RoomAgainAfterPop) {
    RingBuffer<int, 2> buffer;
    (void)buffer.push(1);
    (void)buffer.push(2);
    ASSERT_EQ(buffer.push(3), PushResult::rejected);

    buffer.pop();

    EXPECT_EQ(buffer.push(3), PushResult::stored);
    EXPECT_EQ(buffer.front(), 2);
    EXPECT_EQ(buffer.back(), 3);
}

// --- Overwrite oldest ---------------------------------------------------

TEST(RingBufferOverwrite, PushOnFullReplacesTheOldest) {
    Overwriting<int, 3> buffer;
    for (int i = 1; i <= 3; ++i) {
        EXPECT_EQ(buffer.push(i), PushResult::stored);
    }

    EXPECT_EQ(buffer.push(4), PushResult::overwrote_oldest);

    EXPECT_TRUE(buffer.full());
    EXPECT_EQ(buffer.size(), 3u); // never grows past N
    EXPECT_EQ(buffer.at(0), 2);   // 1 is gone
    EXPECT_EQ(buffer.at(1), 3);
    EXPECT_EQ(buffer.at(2), 4);
}

TEST(RingBufferOverwrite, KeepsTheLastNValues) {
    Overwriting<int, 4> buffer;

    for (int i = 0; i < 10; ++i) {
        (void)buffer.push(i); // a log that keeps the latest 4 entries
    }

    ASSERT_EQ(buffer.size(), 4u);
    for (std::size_t k = 0; k < 4; ++k) {
        EXPECT_EQ(buffer.at(k), static_cast<int>(6 + k)); // 6 7 8 9
    }
}

TEST(RingBufferOverwrite, StoredUntilFull) {
    Overwriting<int, 2> buffer;

    EXPECT_EQ(buffer.push(1), PushResult::stored);
    EXPECT_EQ(buffer.push(2), PushResult::stored);
    EXPECT_EQ(buffer.push(3), PushResult::overwrote_oldest);
    buffer.pop();
    EXPECT_EQ(buffer.push(4), PushResult::stored); // there's room again
}

TEST(RingBufferOverwrite, CapacityOneAlwaysHoldsTheLast) {
    Overwriting<std::string, 1> buffer;

    (void)buffer.push("a");
    (void)buffer.push("b");
    (void)buffer.push("c");

    EXPECT_EQ(buffer.size(), 1u);
    EXPECT_EQ(buffer.front(), "c");
}

TEST(RingBufferOverwrite, OverwritingWithItsOwnOldestElement) {
    // push(front()) on a full buffer: the value comes from the very slot
    // about to be overwritten (self-assignment). The oldest becomes the
    // newest, and the order rotates.
    Overwriting<std::string, 3> buffer;
    (void)buffer.push(std::string(30, 'a'));
    (void)buffer.push(std::string(30, 'b'));
    (void)buffer.push(std::string(30, 'c'));

    EXPECT_EQ(buffer.push(buffer.front()), PushResult::overwrote_oldest);

    EXPECT_EQ(buffer.at(0), std::string(30, 'b'));
    EXPECT_EQ(buffer.at(1), std::string(30, 'c'));
    EXPECT_EQ(buffer.at(2), std::string(30, 'a'));
}

TEST(RingBufferOverwrite, OverwrittenElementIsReleased) {
    // The old element is assigned over, so whatever it owned is freed
    // at that moment, not later.
    Overwriting<std::shared_ptr<int>, 2> buffer;
    auto first = std::make_shared<int>(1);
    (void)buffer.push(first);
    (void)buffer.push(std::make_shared<int>(2));
    ASSERT_EQ(first.use_count(), 2); // ours + the buffer's

    (void)buffer.push(std::make_shared<int>(3));

    EXPECT_EQ(first.use_count(), 1); // the buffer's copy is gone
}

} // namespace
