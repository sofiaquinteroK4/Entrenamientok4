// Day 4: basic behavior — simple push/pop, FIFO order, empty/full,
// capacity, and errors on an empty buffer. No wraparound yet (that's
// test_wraparound.cpp): every test here stays within the first N pushes.

#include "ringbuffer/RingBuffer.hpp"

#include <gtest/gtest.h>

#include <stdexcept>

using ringbuffer::PushResult;
using ringbuffer::RingBuffer;

namespace {

// The capacity is part of the type: known at compile time, no object
// needed.
static_assert(RingBuffer<int, 4>::capacity() == 4);
static_assert(RingBuffer<int, 1>::capacity() == 1);
// Default policy is reject.
static_assert(RingBuffer<int, 4>::policy == ringbuffer::OverflowPolicy::reject);

TEST(RingBufferBasic, StartsEmpty) {
    RingBuffer<int, 4> buffer;

    EXPECT_TRUE(buffer.empty());
    EXPECT_FALSE(buffer.full());
    EXPECT_EQ(buffer.size(), 0u);
    EXPECT_EQ(buffer.capacity(), 4u);
}

TEST(RingBufferBasic, PushThenPopOne) {
    RingBuffer<int, 4> buffer;

    EXPECT_EQ(buffer.push(42), PushResult::stored);
    ASSERT_EQ(buffer.size(), 1u);
    EXPECT_EQ(buffer.front(), 42);
    EXPECT_EQ(buffer.back(), 42); // a single element is both ends

    buffer.pop();

    EXPECT_TRUE(buffer.empty());
}

TEST(RingBufferBasic, PopsInFifoOrder) {
    RingBuffer<int, 4> buffer;
    (void)buffer.push(1);
    (void)buffer.push(2);
    (void)buffer.push(3);

    EXPECT_EQ(buffer.front(), 1); // the oldest, unlike Stack's top()
    buffer.pop();
    EXPECT_EQ(buffer.front(), 2);
    buffer.pop();
    EXPECT_EQ(buffer.front(), 3);
    buffer.pop();
    EXPECT_TRUE(buffer.empty());
}

TEST(RingBufferBasic, FrontIsOldestBackIsNewest) {
    RingBuffer<int, 4> buffer;

    (void)buffer.push(10);
    (void)buffer.push(20);
    (void)buffer.push(30);

    EXPECT_EQ(buffer.front(), 10);
    EXPECT_EQ(buffer.back(), 30);
    EXPECT_EQ(buffer.at(1), 20);
}

TEST(RingBufferBasic, FullAfterCapacityPushes) {
    RingBuffer<int, 3> buffer;

    for (int i = 0; i < 3; ++i) {
        EXPECT_FALSE(buffer.full());
        EXPECT_EQ(buffer.push(i), PushResult::stored);
    }

    EXPECT_TRUE(buffer.full());
    EXPECT_EQ(buffer.size(), 3u);
    buffer.pop();
    EXPECT_FALSE(buffer.full()); // one pop makes room again
}

TEST(RingBufferBasic, FrontAndBackReturnReferences) {
    RingBuffer<int, 4> buffer;
    (void)buffer.push(1);
    (void)buffer.push(2);

    buffer.front() = 100;
    buffer.back() = 200;

    EXPECT_EQ(buffer.at(0), 100);
    EXPECT_EQ(buffer.at(1), 200);
}

TEST(RingBufferBasic, ConstAccess) {
    RingBuffer<int, 4> buffer;
    (void)buffer.push(5);
    (void)buffer.push(6);
    const auto& view = buffer;

    EXPECT_EQ(view.front(), 5);
    EXPECT_EQ(view.back(), 6);
    EXPECT_EQ(view.at(1), 6);
}

TEST(RingBufferBasic, EmptyBufferThrows) {
    RingBuffer<int, 4> buffer;
    const auto& view = buffer;

    EXPECT_THROW(buffer.pop(), std::out_of_range);
    EXPECT_THROW((void)buffer.front(), std::out_of_range);
    EXPECT_THROW((void)buffer.back(), std::out_of_range);
    EXPECT_THROW((void)view.front(), std::out_of_range);
    EXPECT_THROW((void)view.back(), std::out_of_range);
    EXPECT_TRUE(buffer.empty()); // a failed pop() doesn't break it
}

TEST(RingBufferBasic, AtChecksBounds) {
    RingBuffer<int, 4> buffer;
    (void)buffer.push(1);
    (void)buffer.push(2);

    EXPECT_NO_THROW((void)buffer.at(1));
    // Index 2 is a real slot of the array, but holds no element.
    EXPECT_THROW((void)buffer.at(2), std::out_of_range);
    EXPECT_THROW((void)buffer.at(4), std::out_of_range);
}

TEST(RingBufferBasic, ClearEmptiesAndIsReusable) {
    RingBuffer<int, 3> buffer;
    (void)buffer.push(1);
    (void)buffer.push(2);

    buffer.clear();

    EXPECT_TRUE(buffer.empty());
    EXPECT_EQ(buffer.push(9), PushResult::stored);
    EXPECT_EQ(buffer.front(), 9);
    EXPECT_EQ(buffer.size(), 1u);
}

TEST(RingBufferBasic, CopyIsIndependent) {
    RingBuffer<int, 4> original;
    (void)original.push(1);
    (void)original.push(2);

    RingBuffer<int, 4> copy(original);
    copy.pop();
    (void)copy.push(3);

    EXPECT_EQ(original.front(), 1);
    EXPECT_EQ(original.size(), 2u);
    EXPECT_EQ(copy.front(), 2);
    EXPECT_EQ(copy.back(), 3);
}

TEST(RingBufferBasic, CapacityOne) {
    RingBuffer<int, 1> buffer;

    EXPECT_EQ(buffer.push(7), PushResult::stored);
    EXPECT_TRUE(buffer.full());
    EXPECT_EQ(buffer.push(8), PushResult::rejected);
    EXPECT_EQ(buffer.front(), 7);
    buffer.pop();
    EXPECT_EQ(buffer.push(8), PushResult::stored);
    EXPECT_EQ(buffer.front(), 8);
}

} // namespace
