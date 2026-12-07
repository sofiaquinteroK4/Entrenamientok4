#include "threadpool/ThreadPool.hpp"
#include "check.hpp"

#include <future>
#include <memory>
#include <stdexcept>
#include <string>
#include <type_traits>
#include <vector>

// Test: submit() and its futures (Days 1, 3 and 4). Each function covers
// one behavior, arrange-act-assert.

using threadpool::ThreadPool;

// Day 1 decisions, checked at compile time.
static_assert(!std::is_copy_constructible_v<ThreadPool>);
static_assert(!std::is_move_constructible_v<ThreadPool>);
static_assert(!std::is_convertible_v<std::size_t, ThreadPool>); // explicit
int add(int a, int b) { return a + b; }
void nothing() {}

// submit() returns a future of whatever the call returns.
// (C++17 doesn't allow a lambda inside decltype, hence named functions.)
static_assert(std::is_same_v<decltype(std::declval<ThreadPool&>().submit(add, 1, 2)),
                             std::future<int>>);
static_assert(std::is_same_v<decltype(std::declval<ThreadPool&>().submit(nothing)),
                             std::future<void>>);

void size_is_the_requested_thread_count() {
    ThreadPool pool(3);

    CHECK(pool.size() == 3);
}

void zero_threads_means_default_count() {
    ThreadPool pool(0);

    CHECK(pool.size() == ThreadPool::default_thread_count());
    CHECK(pool.size() >= 1);
}

void returns_the_value() {
    ThreadPool pool(2);

    auto result = pool.submit([] { return 6 * 7; });

    CHECK(result.get() == 42);
}

void passes_arguments() {
    ThreadPool pool(2);

    auto result = pool.submit(add, 2, 3);

    CHECK(result.get() == 5);
}

void void_task_can_be_waited_for() {
    ThreadPool pool(2);
    int written = 0;

    auto done = pool.submit([&written] { written = 1; });
    done.get(); // happens-before: after get(), the write is visible

    CHECK(written == 1);
}

void std_ref_passes_by_reference() {
    ThreadPool pool(2);
    int target = 0;

    pool.submit([](int& t) { t = 99; }, std::ref(target)).get();

    CHECK(target == 99);
}

void arguments_are_copied_by_default() {
    ThreadPool pool(2);
    std::string original = "abc";

    auto result = pool.submit([](std::string s) { s += "!"; return s; }, original);

    CHECK(result.get() == "abc!");
    CHECK(original == "abc"); // the task got a copy
}

void move_only_argument_and_result() {
    ThreadPool pool(2);
    auto input = std::make_unique<int>(4);

    auto result = pool.submit(
        [](std::unique_ptr<int> p) { return std::make_unique<int>(*p * 2); }, std::move(input));
    const std::unique_ptr<int> output = result.get();

    CHECK(input == nullptr); // moved into the task
    CHECK(output != nullptr);
    CHECK(*output == 8);
}

void member_function_and_object() {
    struct Counter {
        int value = 0;
        int add(int n) { return value += n; }
    };
    ThreadPool pool(2);
    Counter counter;

    auto result = pool.submit(&Counter::add, &counter, 5);

    CHECK(result.get() == 5);
    CHECK(counter.value == 5);
}

void mutable_lambda_keeps_its_state() {
    ThreadPool pool(1);

    auto result = pool.submit([n = 0]() mutable { ++n; ++n; return n; });

    CHECK(result.get() == 2);
}

void exception_reaches_the_future() {
    ThreadPool pool(2);

    auto result = pool.submit([]() -> int { throw std::logic_error("boom"); });

    CHECK_THROWS(result.get(), std::logic_error);
}

void pool_keeps_working_after_a_task_throws() {
    // One worker: if the exception killed it, the second task would
    // never run (and the test would hit the TIMEOUT).
    ThreadPool pool(1);
    auto failing = pool.submit([] { throw std::runtime_error("first"); });

    auto next = pool.submit([] { return 7; });

    CHECK_THROWS(failing.get(), std::runtime_error);
    CHECK(next.get() == 7);
}

void each_future_gets_its_own_result() {
    ThreadPool pool(4);
    std::vector<std::future<int>> results;

    for (int i = 0; i < 1000; ++i) results.push_back(pool.submit([i] { return i * 3; }));

    bool all_match = true;
    for (int i = 0; i < 1000; ++i) {
        all_match = all_match && results[static_cast<std::size_t>(i)].get() == i * 3;
    }
    CHECK(all_match);
}

int main() {
    size_is_the_requested_thread_count();
    zero_threads_means_default_count();
    returns_the_value();
    passes_arguments();
    void_task_can_be_waited_for();
    std_ref_passes_by_reference();
    arguments_are_copied_by_default();
    move_only_argument_and_result();
    member_function_and_object();
    mutable_lambda_keeps_its_state();
    exception_reaches_the_future();
    pool_keeps_working_after_a_task_throws();
    each_future_gets_its_own_result();
    return check::report("pool_submit");
}
