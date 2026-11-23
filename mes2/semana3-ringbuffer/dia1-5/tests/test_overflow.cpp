// Day 3: what push() does when the buffer is full, for each policy.

#include "ringbuffer/RingBuffer.hpp"

#include <gtest/gtest.h>

#include <cstddef>
#include <deque>
#include <memory>
#include <random>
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

// --- Week 4, Day 1: more overflow cases ---------------------------------

TEST(RingBufferReject, ManyRejectsInARowChangeNothing) {
    RingBuffer<int, 3> buffer;
    for (int i = 1; i <= 3; ++i) {
        (void)buffer.push(i);
    }
    const RingBuffer<int, 3> before = buffer;

    for (int i = 0; i < 50; ++i) {
        ASSERT_EQ(buffer.push(100 + i), PushResult::rejected) << "push #" << i;
    }

    EXPECT_TRUE(buffer == before);
    EXPECT_EQ(buffer.size(), 3u);
}

TEST(RingBufferReject, RejectsWhenFullAfterWrapping) {
    // Full with head_ != 0: "full" must come from size_, not from where
    // the next free slot would be.
    RingBuffer<int, 3> buffer;
    for (int i = 1; i <= 3; ++i) {
        (void)buffer.push(i);
    }
    buffer.pop();
    buffer.pop();
    (void)buffer.push(4);
    (void)buffer.push(5); // full again: 3 4 5, head_ == 2

    EXPECT_EQ(buffer.push(6), PushResult::rejected);

    EXPECT_EQ(buffer.at(0), 3);
    EXPECT_EQ(buffer.at(2), 5);
}

TEST(RingBufferOverwrite, ResultCountsMatchWhatWasLost) {
    // Of `total` pushes into a buffer of N, the first N are stored and
    // every later one overwrites: exactly total - N values are lost.
    Overwriting<int, 4> buffer;
    int stored = 0;
    int overwritten = 0;

    for (int i = 0; i < 25; ++i) {
        const PushResult result = buffer.push(i);
        stored += result == PushResult::stored ? 1 : 0;
        overwritten += result == PushResult::overwrote_oldest ? 1 : 0;
        ASSERT_NE(result, PushResult::rejected); // this policy never rejects
    }

    EXPECT_EQ(stored, 4);
    EXPECT_EQ(overwritten, 21);
}

TEST(RingBufferOverwrite, ExactlyWholeLaps) {
    // 3 full laps over N = 4: head_ is back at slot 0, and the contents
    // are the last 4 values, in order.
    Overwriting<int, 4> buffer;

    for (int i = 0; i < 12; ++i) {
        (void)buffer.push(i);
    }

    EXPECT_EQ(buffer.front(), 8);
    EXPECT_EQ(buffer.back(), 11);
}

TEST(RingBufferOverwrite, InterleavedWithPops) {
    Overwriting<int, 3> buffer;
    for (int i = 1; i <= 3; ++i) {
        (void)buffer.push(i);
    }
    (void)buffer.push(4); // 2 3 4
    buffer.pop();         // 3 4

    EXPECT_EQ(buffer.push(5), PushResult::stored); // 3 4 5, room after the pop
    EXPECT_EQ(buffer.push(6), PushResult::overwrote_oldest); // 4 5 6

    EXPECT_EQ(buffer.at(0), 4);
    EXPECT_EQ(buffer.at(1), 5);
    EXPECT_EQ(buffer.at(2), 6);
}

TEST(RingBufferOverwrite, MoveOnlyTypeReleasesTheOverwritten) {
    Overwriting<std::unique_ptr<int>, 2> buffer;
    (void)buffer.push(std::make_unique<int>(1));
    (void)buffer.push(std::make_unique<int>(2));
    auto third = std::make_unique<int>(3);
    int* third_raw = third.get();

    EXPECT_EQ(buffer.push(std::move(third)), PushResult::overwrote_oldest);

    EXPECT_EQ(third, nullptr); // moved in (only a *rejected* push keeps it)
    EXPECT_EQ(*buffer.front(), 2);
    EXPECT_EQ(buffer.back().get(), third_raw);
    // The 1 was freed by the assignment; ASan / leak checkers would
    // report it otherwise.
}

// A model of each policy built on std::deque, which is known to be
// right. The random test below runs the same operations on both and
// compares after every step.
template <OverflowPolicy Policy>
struct Model {
    std::deque<int> items;
    std::size_t capacity;

    PushResult push(int value) {
        if (items.size() < capacity) {
            items.push_back(value);
            return PushResult::stored;
        }
        if constexpr (Policy == OverflowPolicy::reject) {
            return PushResult::rejected;
        } else {
            items.pop_front();
            items.push_back(value);
            return PushResult::overwrote_oldest;
        }
    }
};

template <OverflowPolicy Policy>
void run_random_model_check(unsigned seed) {
    constexpr std::size_t N = 5;
    RingBuffer<int, N, Policy> buffer;
    Model<Policy> model{{}, N};
    // A fixed seed: the "random" sequence is the same on every run and
    // every machine, so a failure can always be reproduced.
    std::mt19937 rng(seed);
    // 60% pushes, so the buffer spends most of its time full or nearly:
    // that's where overflow happens.
    std::uniform_int_distribution<int> percent(0, 99);

    for (int step = 0; step < 10000; ++step) {
        if (percent(rng) < 60) {
            ASSERT_EQ(buffer.push(step), model.push(step)) << "seed " << seed << ", step " << step;
        } else if (!model.items.empty()) {
            buffer.pop();
            model.items.pop_front();
        } else {
            ASSERT_THROW(buffer.pop(), std::out_of_range) << "step " << step;
        }

        ASSERT_EQ(buffer.size(), model.items.size()) << "step " << step;
        ASSERT_EQ(buffer.full(), model.items.size() == N) << "step " << step;
        for (std::size_t k = 0; k < model.items.size(); ++k) {
            ASSERT_EQ(buffer.at(k), model.items[k]) << "step " << step << ", index " << k;
        }
    }
}

TEST(RingBufferRandomModel, RejectPolicy) {
    run_random_model_check<OverflowPolicy::reject>(2026);
}

TEST(RingBufferRandomModel, OverwritePolicy) {
    run_random_model_check<OverflowPolicy::overwrite_oldest>(2026);
}

} // namespace
