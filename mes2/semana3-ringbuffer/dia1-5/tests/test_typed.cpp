// Week 4, Day 2: the same tests for every element type the plan asks for
// (int, std::string, a struct of our own), each with both overflow
// policies: 3 types x 2 policies = 6 instantiations of every TYPED_TEST.
//
// Week 3's tests used int almost everywhere, plus one-off tests for
// special types (test_tipos.cpp). A typed test runs the *whole* behavior
// with each type instead, so a bug that only shows with, say, a type
// that owns heap memory can't hide behind int.

#include "ringbuffer/RingBuffer.hpp"

#include <gtest/gtest.h>

#include <cstddef>
#include <ostream>
#include <stdexcept>
#include <string>
#include <type_traits>
#include <utility>

using ringbuffer::OverflowPolicy;
using ringbuffer::PushResult;
using ringbuffer::RingBuffer;

namespace {

// --- The struct of our own -------------------------------------------
// A sensor reading: several members, one of them a std::string (so it
// owns heap memory and its copy/move/destruction do real work), and an
// operator== the tests (and RingBuffer's operator==) need.
struct Reading {
    std::string sensor;
    double value = 0.0;
    int sequence = 0;

    friend bool operator==(const Reading& a, const Reading& b) {
        return a.sensor == b.sensor && a.value == b.value && a.sequence == b.sequence;
    }

    // So a failing EXPECT_EQ prints the reading instead of raw bytes.
    friend std::ostream& operator<<(std::ostream& os, const Reading& r) {
        return os << "Reading{" << r.sensor << ", " << r.value << ", #" << r.sequence << "}";
    }
};

// A distinct value for each i, whatever T is. `if constexpr` (Week 1,
// Day 3) picks the construction per type at compile time.
template <typename T>
T make_value(int i) {
    if constexpr (std::is_same_v<T, int>) {
        return i;
    } else if constexpr (std::is_same_v<T, std::string>) {
        // Longer than the small-string buffer: really on the heap.
        return "value-" + std::string(24, 'x') + std::to_string(i);
    } else {
        static_assert(std::is_same_v<T, Reading>);
        return Reading{"thermometer-" + std::to_string(i % 3), 20.0 + i * 0.5, i};
    }
}

// --- The 6 configurations -------------------------------------------
template <typename T, OverflowPolicy P>
struct Config {
    using value_type = T;
    static constexpr OverflowPolicy policy = P;
    static constexpr std::size_t capacity = 4;
    using Buffer = RingBuffer<T, capacity, P>;
};

constexpr auto reject = OverflowPolicy::reject;
constexpr auto overwrite = OverflowPolicy::overwrite_oldest;

using Configs = ::testing::Types<Config<int, reject>, Config<int, overwrite>,
                                 Config<std::string, reject>, Config<std::string, overwrite>,
                                 Config<Reading, reject>, Config<Reading, overwrite>>;

struct ConfigNames {
    template <typename C>
    static std::string GetName(int /*index*/) {
        std::string type;
        if constexpr (std::is_same_v<typename C::value_type, int>) {
            type = "int";
        } else if constexpr (std::is_same_v<typename C::value_type, std::string>) {
            type = "string";
        } else {
            type = "Reading";
        }
        return type + (C::policy == reject ? "_reject" : "_overwrite");
    }
};

template <typename C>
class RingBufferTyped : public ::testing::Test {
protected:
    // Named Value, not T: each test body declares its own local
    // `using T = typename TestFixture::Value;`, and a member called T
    // would be shadowed by it (GCC's -Wshadow warns; Clang doesn't).
    using Value = typename C::value_type;
    using Buffer = typename C::Buffer;
    static constexpr std::size_t N = C::capacity;

    // Pushes make_value(first), ..., make_value(first + count - 1).
    static void push_range(Buffer& buffer, int first, int count) {
        for (int i = first; i < first + count; ++i) {
            (void)buffer.push(make_value<Value>(i));
        }
    }
};

TYPED_TEST_SUITE(RingBufferTyped, Configs, ConfigNames);

// `TestFixture::` reaches the fixture's members from inside a typed test
// (it's a dependent base class, so they aren't found otherwise).

TYPED_TEST(RingBufferTyped, StartsEmpty) {
    typename TestFixture::Buffer buffer;

    EXPECT_TRUE(buffer.empty());
    EXPECT_EQ(buffer.size(), 0u);
    EXPECT_EQ(buffer.capacity(), TestFixture::N);
}

TYPED_TEST(RingBufferTyped, PushPopFifo) {
    using T = typename TestFixture::Value;
    typename TestFixture::Buffer buffer;

    TestFixture::push_range(buffer, 0, 3);

    for (int i = 0; i < 3; ++i) {
        ASSERT_FALSE(buffer.empty());
        EXPECT_EQ(buffer.front(), make_value<T>(i));
        buffer.pop();
    }
    EXPECT_TRUE(buffer.empty());
}

TYPED_TEST(RingBufferTyped, CopiesLvaluesMovesRvalues) {
    using T = typename TestFixture::Value;
    typename TestFixture::Buffer buffer;
    T kept = make_value<T>(1);

    EXPECT_EQ(buffer.push(kept), PushResult::stored);
    EXPECT_EQ(buffer.push(make_value<T>(2)), PushResult::stored);

    EXPECT_EQ(kept, make_value<T>(1)); // an lvalue is copied, not moved from
    EXPECT_EQ(buffer.front(), make_value<T>(1));
    EXPECT_EQ(buffer.back(), make_value<T>(2));
}

TYPED_TEST(RingBufferTyped, OverflowFollowsThePolicy) {
    using T = typename TestFixture::Value;
    constexpr int n = static_cast<int>(TestFixture::N);
    typename TestFixture::Buffer buffer;
    TestFixture::push_range(buffer, 0, n);
    ASSERT_TRUE(buffer.full());

    const PushResult result = buffer.push(make_value<T>(n));

    EXPECT_EQ(buffer.size(), TestFixture::N); // never grows past N
    if constexpr (TestFixture::Buffer::policy == OverflowPolicy::reject) {
        EXPECT_EQ(result, PushResult::rejected);
        EXPECT_EQ(buffer.front(), make_value<T>(0)); // unchanged
        EXPECT_EQ(buffer.back(), make_value<T>(n - 1));
    } else {
        EXPECT_EQ(result, PushResult::overwrote_oldest);
        EXPECT_EQ(buffer.front(), make_value<T>(1)); // 0 was dropped
        EXPECT_EQ(buffer.back(), make_value<T>(n));
    }
}

TYPED_TEST(RingBufferTyped, UnderflowThrows) {
    typename TestFixture::Buffer buffer;
    TestFixture::push_range(buffer, 0, 1);
    buffer.pop();

    EXPECT_THROW(buffer.pop(), std::out_of_range);
    EXPECT_THROW((void)buffer.front(), std::out_of_range);
    EXPECT_THROW((void)buffer.back(), std::out_of_range);
    EXPECT_TRUE(buffer.empty());
}

TYPED_TEST(RingBufferTyped, OrderSurvivesManyWraps) {
    using T = typename TestFixture::Value;
    constexpr int n = static_cast<int>(TestFixture::N);
    typename TestFixture::Buffer buffer;

    // A sliding window: pop when full, so both policies store every push.
    for (int i = 0; i < 5 * n + 1; ++i) {
        if (buffer.full()) {
            buffer.pop();
        }
        ASSERT_EQ(buffer.push(make_value<T>(i)), PushResult::stored);
    }

    // Holds the last n values: 4n + 1 .. 5n.
    for (int k = 0; k < n; ++k) {
        EXPECT_EQ(buffer.at(static_cast<std::size_t>(k)), make_value<T>(4 * n + 1 + k));
    }
}

TYPED_TEST(RingBufferTyped, CopyIsIndependent) {
    using T = typename TestFixture::Value;
    typename TestFixture::Buffer original;
    TestFixture::push_range(original, 0, 2);

    typename TestFixture::Buffer copy = original;
    copy.front() = make_value<T>(99);
    copy.pop();

    EXPECT_EQ(original.size(), 2u);
    EXPECT_EQ(original.front(), make_value<T>(0));
    EXPECT_EQ(copy.size(), 1u);
}

TYPED_TEST(RingBufferTyped, CopyAndMoveOfAWrappedBufferKeepTheOrder) {
    // Copy and move rebuild the elements starting at slot 0, so they must
    // read the source from its head_, not from slot 0. Only visible when
    // the source has wrapped: here head_ == 3 and the order is 3 4 5.
    using T = typename TestFixture::Value;
    typename TestFixture::Buffer source;
    TestFixture::push_range(source, 0, 4);
    source.pop();
    source.pop();
    source.pop();
    TestFixture::push_range(source, 4, 2); // 3 4 5, two of them wrapped

    typename TestFixture::Buffer copy(source);
    typename TestFixture::Buffer assigned;
    assigned = source;
    typename TestFixture::Buffer moved(std::move(source));

    for (const auto* b : {&copy, &assigned, &moved}) {
        ASSERT_EQ(b->size(), 3u);
        EXPECT_EQ(b->at(0), make_value<T>(3));
        EXPECT_EQ(b->at(1), make_value<T>(4));
        EXPECT_EQ(b->at(2), make_value<T>(5));
    }
}

TYPED_TEST(RingBufferTyped, MovedFromIsEmptyAndReusable) {
    using T = typename TestFixture::Value;
    typename TestFixture::Buffer source;
    TestFixture::push_range(source, 0, 3);

    typename TestFixture::Buffer moved(std::move(source));

    EXPECT_EQ(moved.size(), 3u);
    EXPECT_EQ(moved.front(), make_value<T>(0));
    // The moved-from buffer is empty, not "3 elements in an unspecified
    // state" (see the Day 5 adjustment in the README).
    EXPECT_TRUE(source.empty());
    EXPECT_EQ(source.push(make_value<T>(7)), PushResult::stored);
    EXPECT_EQ(source.front(), make_value<T>(7));
}

TYPED_TEST(RingBufferTyped, MoveAssignmentEmptiesTheSource) {
    using T = typename TestFixture::Value;
    typename TestFixture::Buffer source;
    typename TestFixture::Buffer target;
    TestFixture::push_range(source, 0, 2);
    TestFixture::push_range(target, 10, 4);

    target = std::move(source);

    EXPECT_EQ(target.size(), 2u);
    EXPECT_EQ(target.front(), make_value<T>(0));
    EXPECT_EQ(target.back(), make_value<T>(1));
    EXPECT_TRUE(source.empty());
}

TYPED_TEST(RingBufferTyped, SelfMoveAssignmentKeepsTheContents) {
    using T = typename TestFixture::Value;
    typename TestFixture::Buffer buffer;
    TestFixture::push_range(buffer, 0, 2);
    auto& alias = buffer; // through a reference, so it's not an obvious self-move

    buffer = std::move(alias);

    EXPECT_EQ(buffer.size(), 2u);
    EXPECT_EQ(buffer.front(), make_value<T>(0));
}

TYPED_TEST(RingBufferTyped, EqualityComparesContents) {
    using T = typename TestFixture::Value;
    typename TestFixture::Buffer a;
    typename TestFixture::Buffer b;
    TestFixture::push_range(a, 0, 3);
    // Same contents in b, but reached through a wrap.
    TestFixture::push_range(b, 100, 3);
    b.pop();
    b.pop();
    b.pop();
    TestFixture::push_range(b, 0, 3);

    EXPECT_TRUE(a == b);
    b.back() = make_value<T>(42);
    EXPECT_TRUE(a != b);
}

TYPED_TEST(RingBufferTyped, ClearDestroysAndAllowsReuse) {
    using T = typename TestFixture::Value;
    typename TestFixture::Buffer buffer;
    TestFixture::push_range(buffer, 0, 4);

    buffer.clear();
    TestFixture::push_range(buffer, 20, 2);

    EXPECT_EQ(buffer.size(), 2u);
    EXPECT_EQ(buffer.front(), make_value<T>(20));
}

// Moves are noexcept whenever T's are, so std::vector<RingBuffer<...>>
// moves buffers instead of copying them when it reallocates.
static_assert(std::is_nothrow_move_constructible_v<RingBuffer<int, 4>>);
static_assert(std::is_nothrow_move_assignable_v<RingBuffer<int, 4>>);
static_assert(std::is_nothrow_move_constructible_v<RingBuffer<std::string, 4>>);
static_assert(std::is_nothrow_move_constructible_v<RingBuffer<Reading, 4, overwrite>>);

} // namespace
