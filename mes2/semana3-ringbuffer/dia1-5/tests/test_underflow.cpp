// Week 4, Day 1: underflow — reading or removing from an empty buffer.
//
// Week 3 checked that each accessor throws on a buffer that was never
// used. Here: every way of reaching "empty" (never used, drained, drained
// after wrapping, cleared), both policies, and that failing many times in
// a row doesn't corrupt the state (size_ is unsigned: a decrement below 0
// would wrap around to a huge number, and full() would become true).

#include "ringbuffer/RingBuffer.hpp"

#include <gtest/gtest.h>

#include <cstddef>
#include <stdexcept>
#include <string>

using ringbuffer::OverflowPolicy;
using ringbuffer::PushResult;
using ringbuffer::RingBuffer;

namespace {

// Every read/remove operation must throw std::out_of_range, and the
// buffer must be left exactly as it was: empty and usable.
template <typename Buffer>
void expect_underflow_everywhere(Buffer& buffer) {
    const Buffer& view = buffer;

    EXPECT_THROW(buffer.pop(), std::out_of_range);
    EXPECT_THROW((void)buffer.front(), std::out_of_range);
    EXPECT_THROW((void)buffer.back(), std::out_of_range);
    EXPECT_THROW((void)buffer.at(0), std::out_of_range);
    EXPECT_THROW((void)view.front(), std::out_of_range);
    EXPECT_THROW((void)view.back(), std::out_of_range);
    EXPECT_THROW((void)view.at(0), std::out_of_range);

    EXPECT_TRUE(buffer.empty());
    EXPECT_FALSE(buffer.full());
    EXPECT_EQ(buffer.size(), 0u);
}

// Both policies: underflow doesn't depend on the overflow policy, but it
// is a different type, so it gets its own instantiation of every member.
template <typename Buffer>
class RingBufferUnderflow : public ::testing::Test {};

using BothPolicies = ::testing::Types<RingBuffer<int, 3, OverflowPolicy::reject>,
                                      RingBuffer<int, 3, OverflowPolicy::overwrite_oldest>>;

struct PolicyNames {
    template <typename Buffer>
    static std::string GetName(int /*index*/) {
        return Buffer::policy == OverflowPolicy::reject ? "reject" : "overwrite";
    }
};

TYPED_TEST_SUITE(RingBufferUnderflow, BothPolicies, PolicyNames);

TYPED_TEST(RingBufferUnderflow, NeverUsed) {
    TypeParam buffer;

    expect_underflow_everywhere(buffer);
}

TYPED_TEST(RingBufferUnderflow, OnePopTooManyAfterDraining) {
    TypeParam buffer;
    for (int i = 0; i < 3; ++i) {
        (void)buffer.push(i);
    }
    for (int i = 0; i < 3; ++i) {
        buffer.pop(); // the 3 that are there
    }

    expect_underflow_everywhere(buffer); // the 4th pop
}

TYPED_TEST(RingBufferUnderflow, DrainedAfterWrapping) {
    // head_ is no longer 0 when the buffer becomes empty: the empty check
    // must use size_, not compare head_ with anything.
    TypeParam buffer;
    for (int i = 0; i < 3; ++i) {
        (void)buffer.push(i);
    }
    buffer.pop();
    buffer.pop();
    (void)buffer.push(3); // wraps to slot 0
    while (!buffer.empty()) {
        buffer.pop();
    }

    expect_underflow_everywhere(buffer);
}

TYPED_TEST(RingBufferUnderflow, AfterClear) {
    TypeParam buffer;
    (void)buffer.push(1);
    (void)buffer.push(2);

    buffer.clear();

    expect_underflow_everywhere(buffer);
}

TYPED_TEST(RingBufferUnderflow, RepeatedUnderflowDoesNotCorruptTheState) {
    TypeParam buffer;

    for (int i = 0; i < 10; ++i) {
        EXPECT_THROW(buffer.pop(), std::out_of_range);
    }

    // If a failed pop() had decremented size_, it would now be a huge
    // number (unsigned wraparound) and the buffer would look full.
    EXPECT_EQ(buffer.size(), 0u);
    EXPECT_FALSE(buffer.full());
    EXPECT_EQ(buffer.push(7), PushResult::stored);
    EXPECT_EQ(buffer.front(), 7);
    EXPECT_EQ(buffer.back(), 7);
    EXPECT_EQ(buffer.size(), 1u);
}

TYPED_TEST(RingBufferUnderflow, UsableAgainAfterUnderflow) {
    TypeParam buffer;
    (void)buffer.push(1);
    buffer.pop();
    EXPECT_THROW(buffer.pop(), std::out_of_range);

    for (int i = 10; i < 13; ++i) {
        EXPECT_EQ(buffer.push(i), PushResult::stored);
    }

    EXPECT_TRUE(buffer.full());
    EXPECT_EQ(buffer.at(0), 10);
    EXPECT_EQ(buffer.at(2), 12);
}

TYPED_TEST(RingBufferUnderflow, AtJustPastTheEndAfterWrapping) {
    // at(size()) is the classic off-by-one: the slot exists physically,
    // but holds no element.
    TypeParam buffer;
    for (int i = 0; i < 3; ++i) {
        (void)buffer.push(i);
    }
    buffer.pop();
    (void)buffer.push(3); // full again, head_ == 1
    buffer.pop();         // 2 elements: 2 3

    EXPECT_EQ(buffer.at(buffer.size() - 1), 3);
    EXPECT_THROW((void)buffer.at(buffer.size()), std::out_of_range);
    EXPECT_THROW((void)buffer.at(static_cast<std::size_t>(-1)), std::out_of_range);
}

TEST(RingBufferUnderflowMessages, NameTheOperation) {
    RingBuffer<int, 2> buffer;

    auto message_of = [](auto&& operation) -> std::string {
        try {
            operation();
        } catch (const std::out_of_range& e) {
            return e.what();
        }
        return "(did not throw)";
    };

    EXPECT_NE(message_of([&] { buffer.pop(); }).find("pop()"), std::string::npos);
    EXPECT_NE(message_of([&] { (void)buffer.front(); }).find("front()"), std::string::npos);
    EXPECT_NE(message_of([&] { (void)buffer.back(); }).find("back()"), std::string::npos);
    EXPECT_NE(message_of([&] { (void)buffer.at(0); }).find("at()"), std::string::npos);
}

TEST(RingBufferUnderflowCapacityOne, PushPopUnderflowCycle) {
    RingBuffer<int, 1> buffer;

    for (int round = 0; round < 5; ++round) {
        EXPECT_EQ(buffer.push(round), PushResult::stored);
        EXPECT_EQ(buffer.front(), round);
        buffer.pop();
        EXPECT_THROW(buffer.pop(), std::out_of_range);
    }

    EXPECT_TRUE(buffer.empty());
}

} // namespace
