// Day 2 logic: the read/write positions wrap around past the last slot.
// Every test here pushes more than N elements in total (popping in
// between), so the slots get reused and the indices go past N - 1.

#include "ringbuffer/RingBuffer.hpp"

#include <gtest/gtest.h>

#include <cstddef>
#include <deque>
#include <stdexcept>

using ringbuffer::PushResult;
using ringbuffer::RingBuffer;

namespace {

// Fills the buffer with `count` pushes, popping before each push once
// it's full, so it behaves like a sliding window over 0, 1, 2, ...
template <typename Buffer>
void push_sliding(Buffer& buffer, int count) {
    for (int i = 0; i < count; ++i) {
        if (buffer.full()) {
            buffer.pop();
        }
        ASSERT_EQ(buffer.push(i), PushResult::stored);
    }
}

TEST(RingBufferWraparound, OrderSurvivesTheWrap) {
    // The example from RingBuffer.hpp's header comment.
    RingBuffer<int, 4> buffer;
    for (int i = 1; i <= 4; ++i) {
        (void)buffer.push(i);
    }
    buffer.pop();
    buffer.pop();

    (void)buffer.push(5); // goes to slot 0: wrapped
    (void)buffer.push(6); // slot 1

    ASSERT_TRUE(buffer.full());
    EXPECT_EQ(buffer.at(0), 3);
    EXPECT_EQ(buffer.at(1), 4);
    EXPECT_EQ(buffer.at(2), 5);
    EXPECT_EQ(buffer.at(3), 6);
    EXPECT_EQ(buffer.front(), 3);
    EXPECT_EQ(buffer.back(), 6);
}

TEST(RingBufferWraparound, BackIsTheLastPushAfterTheWrap) {
    RingBuffer<int, 3> buffer;
    push_sliding(buffer, 7); // holds 4 5 6, head_ has wrapped twice

    EXPECT_EQ(buffer.front(), 4);
    EXPECT_EQ(buffer.back(), 6);
}

TEST(RingBufferWraparound, ManyLapsMatchStdDeque) {
    // A model check: a std::deque that keeps the last N values is the
    // reference behavior. After every operation, both must agree.
    RingBuffer<int, 5> buffer;
    std::deque<int> model;

    for (int i = 0; i < 100; ++i) {
        // A mix of pushes and pops, so the length and the position of
        // head_ keep changing: two pushes, then one pop, every 3 steps.
        if (i % 3 == 2 && !model.empty()) {
            buffer.pop();
            model.pop_front();
        } else if (!buffer.full()) {
            (void)buffer.push(i);
            model.push_back(i);
        }

        ASSERT_EQ(buffer.size(), model.size()) << "step " << i;
        for (std::size_t k = 0; k < model.size(); ++k) {
            ASSERT_EQ(buffer.at(k), model[k]) << "step " << i << ", index " << k;
        }
    }
}

TEST(RingBufferWraparound, EmptyAgainAfterWrapping) {
    RingBuffer<int, 3> buffer;
    push_sliding(buffer, 5);

    while (!buffer.empty()) {
        buffer.pop();
    }

    EXPECT_EQ(buffer.size(), 0u);
    EXPECT_THROW((void)buffer.front(), std::out_of_range);
    EXPECT_EQ(buffer.push(99), PushResult::stored);
    EXPECT_EQ(buffer.front(), 99);
    EXPECT_EQ(buffer.back(), 99);
}

TEST(RingBufferWraparound, EqualityIgnoresWhereTheDataSits) {
    // Same logical contents (1 2 3), different physical layout:
    // `a` never wrapped, `b` did.
    RingBuffer<int, 4> a;
    (void)a.push(1);
    (void)a.push(2);
    (void)a.push(3);

    RingBuffer<int, 4> b;
    (void)b.push(-1);
    (void)b.push(-2);
    (void)b.push(-3);
    b.pop();
    b.pop();
    b.pop(); // head_ is now 3
    (void)b.push(1); // slot 3
    (void)b.push(2); // slot 0
    (void)b.push(3); // slot 1

    EXPECT_TRUE(a == b);
    b.back() = 4;
    EXPECT_TRUE(a != b);
}

TEST(RingBufferWraparound, ClearResetsAfterWrapping) {
    RingBuffer<int, 3> buffer;
    push_sliding(buffer, 5);

    buffer.clear();
    for (int i = 0; i < 3; ++i) {
        (void)buffer.push(10 + i);
    }

    EXPECT_EQ(buffer.at(0), 10);
    EXPECT_EQ(buffer.at(2), 12);
}

} // namespace
