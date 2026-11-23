// Stack<T> tests, moved from Week 1's CHECK helper to GoogleTest.
//
// The behaviors are the same as in mes2/semana1-templates/dia1-5/tests/;
// what changes is how they're written:
// - TYPED_TEST runs the same test body once per type in StackTypes, so
//   "works with different types" doesn't need a copy per type.
// - EXPECT_* records a failure and keeps going (like CHECK); ASSERT_*
//   stops the current test (for preconditions the rest depends on).
// - EXPECT_THROW replaces CHECK_THROWS.

#include "stackcalc/Stack.hpp"

#include <gtest/gtest.h>

#include <memory>
#include <stdexcept>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>

using stackcalc::Stack;

namespace {

// A distinct value of type T for each i, so the typed tests can fill a
// stack without knowing T. `if constexpr` (Week 1, Day 3) picks the
// right construction per type at compile time.
template <typename T>
T make_value(int i) {
    if constexpr (std::is_same_v<T, bool>) {
        return i % 2 == 1;
    } else if constexpr (std::is_same_v<T, std::string>) {
        // Longer than the small-string buffer, so it owns heap memory.
        return std::string(32, 'a') + std::to_string(i);
    } else {
        return static_cast<T>(i);
    }
}

// --- Typed tests: same body, every type ---------------------------------

template <typename T>
class StackTypedTest : public ::testing::Test {};

using StackTypes = ::testing::Types<int, double, std::string, bool>;

// Names each instantiation after its type, so ctest lists
// "StackTypedTest.StartsEmpty<string>" instead of "...StartsEmpty<2>"
// (with NO_PRETTY_TYPES in tests/CMakeLists.txt; without it, CMake
// rewrites the name with the full "std::basic_string<char, ...>").
// That's with CMake 4.4. Older versions (3.28 to 4.0.3 checked) expect
// a number there and show a garbled name; the test still runs correctly.
// (It's also the third argument of TYPED_TEST_SUITE: leaving it out is a
// C++20 extension that -Wpedantic warns about with Clang.)
struct StackTypeNames {
    template <typename T>
    static std::string GetName(int /*index*/) {
        if constexpr (std::is_same_v<T, int>) {
            return "int";
        } else if constexpr (std::is_same_v<T, double>) {
            return "double";
        } else if constexpr (std::is_same_v<T, std::string>) {
            return "string";
        } else {
            return "bool";
        }
    }
};

TYPED_TEST_SUITE(StackTypedTest, StackTypes, StackTypeNames);

TYPED_TEST(StackTypedTest, StartsEmpty) {
    Stack<TypeParam> stack;

    EXPECT_TRUE(stack.empty());
    EXPECT_EQ(stack.size(), 0u);
}

TYPED_TEST(StackTypedTest, PopsInLifoOrder) {
    Stack<TypeParam> stack;
    for (int i = 0; i < 3; ++i) {
        stack.push(make_value<TypeParam>(i));
    }

    ASSERT_EQ(stack.size(), 3u);
    for (int i = 2; i >= 0; --i) {
        EXPECT_EQ(stack.top(), make_value<TypeParam>(i));
        stack.pop();
    }
    EXPECT_TRUE(stack.empty());
}

TYPED_TEST(StackTypedTest, TopAllowsModifyingTheElement) {
    Stack<TypeParam> stack;
    stack.push(make_value<TypeParam>(0));

    stack.top() = make_value<TypeParam>(1); // works for bool's proxy too

    EXPECT_EQ(stack.top(), make_value<TypeParam>(1));
    EXPECT_EQ(stack.size(), 1u);
}

TYPED_TEST(StackTypedTest, TopAndPopOnEmptyThrow) {
    Stack<TypeParam> stack;
    const Stack<TypeParam>& view = stack;

    EXPECT_THROW((void)stack.top(), std::out_of_range);
    EXPECT_THROW((void)view.top(), std::out_of_range);
    EXPECT_THROW(stack.pop(), std::out_of_range);
    EXPECT_TRUE(stack.empty()); // a failed pop() doesn't break the stack
}

TYPED_TEST(StackTypedTest, CopyIsIndependent) {
    Stack<TypeParam> original;
    original.push(make_value<TypeParam>(0));
    original.push(make_value<TypeParam>(1));

    Stack<TypeParam> copy(original);
    copy.pop();

    EXPECT_EQ(original.size(), 2u);
    EXPECT_EQ(copy.size(), 1u);
    EXPECT_EQ(copy.top(), make_value<TypeParam>(0));
}

TYPED_TEST(StackTypedTest, EqualityComparesElementsInOrder) {
    Stack<TypeParam> a;
    Stack<TypeParam> b;
    Stack<TypeParam> reversed;
    a.push(make_value<TypeParam>(0));
    a.push(make_value<TypeParam>(1));
    b = a;
    reversed.push(make_value<TypeParam>(1));
    reversed.push(make_value<TypeParam>(0));

    EXPECT_TRUE(a == b);
    EXPECT_TRUE(a != reversed);
    EXPECT_TRUE(a != Stack<TypeParam>());
}

// --- Type-specific tests ----------------------------------------------

TEST(StackTest, ReferenceIsTRefExceptForBool) {
    static_assert(std::is_same_v<Stack<int>::reference, int&>);
    static_assert(!std::is_same_v<Stack<bool>::reference, bool&>); // vector<bool> proxy
    SUCCEED();
}

struct Point {
    int x;
    int y;
    // No operator== on purpose: Stack<Point> must still compile.
};

TEST(StackTest, WorksWithATypeWithoutEquality) {
    Stack<Point> stack;

    stack.push({3, 4});
    stack.top().x = 30;

    EXPECT_EQ(stack.top().x, 30);
    EXPECT_EQ(stack.top().y, 4);
}

TEST(StackTest, WorksWithAMoveOnlyType) {
    Stack<std::unique_ptr<int>> stack;
    auto owner = std::make_unique<int>(42);
    int* raw = owner.get();

    stack.push(std::move(owner));

    EXPECT_EQ(owner, nullptr);
    EXPECT_EQ(stack.top().get(), raw); // the same object, not a copy
    std::unique_ptr<int> back = std::move(stack.top());
    stack.pop();
    EXPECT_EQ(*back, 42);
    EXPECT_TRUE(stack.empty());
}

// Counts copies and moves, to check that push(T&&) doesn't copy and that
// moving a Stack doesn't touch its elements.
struct Tracked {
    static inline int copies = 0;
    static inline int moves = 0;
    int value = 0;

    explicit Tracked(int v) : value(v) {}
    Tracked(const Tracked& other) : value(other.value) { ++copies; }
    Tracked(Tracked&& other) noexcept : value(other.value) { ++moves; }
    Tracked& operator=(const Tracked&) = default;
    Tracked& operator=(Tracked&&) noexcept = default;
    ~Tracked() = default;
};

// A fixture: SetUp() runs before every TEST_F in it, so each test starts
// with the counters at zero.
class TrackedStackTest : public ::testing::Test {
protected:
    void SetUp() override { Tracked::copies = Tracked::moves = 0; }
};

TEST_F(TrackedStackTest, PushLvalueCopiesOnce) {
    Stack<Tracked> stack;
    Tracked item(1);

    stack.push(item);

    EXPECT_EQ(Tracked::copies, 1);
    EXPECT_EQ(Tracked::moves, 0);
}

TEST_F(TrackedStackTest, PushRvalueDoesNotCopy) {
    Stack<Tracked> stack;

    stack.push(Tracked(1));
    stack.push(Tracked(2));

    EXPECT_EQ(Tracked::copies, 0);
    EXPECT_GE(Tracked::moves, 2); // vector may also move when it grows
}

TEST_F(TrackedStackTest, MovingAStackDoesNotTouchItsElements) {
    Stack<Tracked> source;
    source.push(Tracked(1));
    const Tracked* top_address = &source.top();
    Tracked::copies = Tracked::moves = 0;

    Stack<Tracked> moved(std::move(source));

    EXPECT_EQ(Tracked::copies, 0);
    EXPECT_EQ(Tracked::moves, 0);
    EXPECT_EQ(&moved.top(), top_address);
}

TEST_F(TrackedStackTest, VectorOfStacksMovesOnReallocation) {
    static_assert(std::is_nothrow_move_constructible_v<Stack<Tracked>>);
    std::vector<Stack<Tracked>> stacks(1);
    stacks.front().push(Tracked(1));
    Tracked::copies = 0;

    for (int i = 0; i < 16; ++i) {
        stacks.emplace_back(); // forces several reallocations
    }

    EXPECT_EQ(Tracked::copies, 0);
    EXPECT_EQ(stacks.front().top().value, 1);
}

} // namespace
