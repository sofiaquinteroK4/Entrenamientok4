// Day 1: std::thread — creation, join/detach, passing arguments.
//
// The theory is in the README; this demo runs each rule. Only the main
// thread prints: every worker writes its result into its own variable,
// and main reads it after join(). Two threads touching different
// variables don't need a mutex (that's Day 2's problem).

#include <atomic>
#include <iostream>
#include <memory>
#include <string>
#include <thread>
#include <utility>
#include <vector>

namespace {

// --- Things a thread can run -------------------------------------------

void square(int x, int& out) { out = x * x; }

struct Multiplier { // a function object
    int factor;
    void operator()(int x, int& out) const { out = x * factor; }
};

class Greeter {
public:
    explicit Greeter(std::string name) : name_(std::move(name)) {}
    void greet(std::string& out) const { out = "hello from " + name_; }

private:
    std::string name_;
};

// --- RAII for threads (Month 1, Week 1, applied to std::thread) --------
// A std::thread that is still joinable when destroyed calls
// std::terminate(). This wrapper joins in its destructor, so an early
// return or an exception can't skip the join. C++20's std::jthread is
// this same idea, in the standard library.
class JoiningThread {
public:
    template <typename F, typename... Args>
    explicit JoiningThread(F&& f, Args&&... args)
        : thread_(std::forward<F>(f), std::forward<Args>(args)...) {}

    ~JoiningThread() {
        if (thread_.joinable()) {
            thread_.join();
        }
    }

    JoiningThread(const JoiningThread&) = delete;
    JoiningThread& operator=(const JoiningThread&) = delete;

private:
    std::thread thread_;
};

void increment(int& value) { ++value; }
void read_copy(const std::string& text, const std::string* original, bool& same_object) {
    same_object = (&text == original);
}
void take_ownership(std::unique_ptr<int> p, int& out) { out = *p; }

} // namespace

int main() {
    std::cout << "=== 1. Creating threads ===\n";
    {
        int a = 0;
        int b = 0;
        int c = 0;
        std::string d;
        Greeter greeter("Greeter");

        // The thread starts running as soon as it's constructed.
        std::thread t1(square, 7, std::ref(a));                    // function
        std::thread t2(Multiplier{3}, 7, std::ref(b));             // function object
        std::thread t3([&c] { c = 100; });                         // lambda
        std::thread t4(&Greeter::greet, &greeter, std::ref(d));    // member function + object

        t1.join();
        t2.join();
        t3.join();
        t4.join();
        // join() synchronizes: everything the thread wrote is visible now.
        std::cout << "function: " << a << ", functor: " << b
                  << ", lambda: " << c << ", member: \"" << d << "\"\n";
    }

    std::cout << "\n=== 2. join() and joinable() ===\n";
    {
        std::thread t([] {});
        std::cout << "after construction, joinable: " << t.joinable() << "\n";
        t.join();
        std::cout << "after join,         joinable: " << t.joinable() << "\n";
        std::thread empty;
        std::cout << "default-constructed joinable: " << empty.joinable()
                  << " (no thread behind it)\n";
        // t.join() again would throw std::system_error: check joinable() first.
    }

    std::cout << "\n=== 3. RAII: a thread that joins itself ===\n";
    {
        int result = 0;
        {
            JoiningThread worker(square, 12, std::ref(result));
            // No join() here: the destructor does it at the closing brace.
        }
        std::cout << "JoiningThread finished: result = " << result << "\n";
    }

    std::cout << "\n=== 4. detach() ===\n";
    {
        // A detached thread runs on its own; nobody can join it again.
        // It must not use anything that may die before it does. This one
        // only uses `done`, which is static (lives until the program ends),
        // and its own copy of `message`.
        static std::atomic<bool> done{false};
        static std::string received;
        std::string message = "copied into the thread";
        std::thread t([message] {
            received = message;
            done.store(true); // atomic: Month 3 covers it later; here it's
                              // just a flag main can read safely
        });
        t.detach();
        std::cout << "after detach, joinable: " << t.joinable() << "\n";
        // No join() to wait on, so main has to check the flag. That is
        // the usual problem with detach: knowing when the thread is done.
        while (!done.load()) {
            std::this_thread::yield();
        }
        std::cout << "detached thread said: \"" << received << "\"\n";
    }

    std::cout << "\n=== 5. Passing arguments ===\n";
    {
        // a) Arguments are COPIED into the new thread, even when the
        //    function takes a reference. std::ref passes the real variable.
        int value = 0;
        std::thread t1(increment, std::ref(value));
        t1.join();
        std::cout << "with std::ref, value = " << value << " (was 0)\n";
        // std::thread t(increment, value);  // doesn't compile: the copy is
        //                                   // an rvalue, int& can't bind to it

        // b) A const& parameter compiles without std::ref, but it refers
        //    to the thread's copy, not the caller's object.
        std::string text = "original";
        bool same_object = true;
        std::thread t2(read_copy, text, &text, std::ref(same_object));
        t2.join();
        std::cout << "const& without std::ref sees the same object: "
                  << std::boolalpha << same_object << "\n";

        // c) Move-only arguments (unique_ptr) must be moved in.
        auto owned = std::make_unique<int>(42);
        int out = 0;
        std::thread t3(take_ownership, std::move(owned), std::ref(out));
        t3.join();
        std::cout << "unique_ptr moved into the thread: " << out
                  << ", caller's pointer is now null: " << (owned == nullptr) << "\n";
    }

    std::cout << "\n=== 6. std::thread is move-only ===\n";
    {
        std::thread a([] {});
        std::thread b = std::move(a); // ownership of the thread moves to b
        std::cout << "after move: a.joinable() = " << a.joinable()
                  << ", b.joinable() = " << b.joinable() << "\n";
        b.join();

        // So containers of threads work with emplace_back / move.
        const unsigned cores = std::thread::hardware_concurrency(); // may be 0 = unknown
        const unsigned n = cores == 0 ? 4 : cores;
        std::vector<int> results(n);
        std::vector<std::thread> workers;
        workers.reserve(n);
        for (unsigned i = 0; i < n; ++i) {
            // Each thread writes only results[i]: no two threads share an element.
            workers.emplace_back([i, &results] { results[i] = static_cast<int>(i * i); });
        }
        for (auto& w : workers) {
            w.join();
        }
        std::cout << "hardware_concurrency: " << cores << ", results:";
        for (int r : results) {
            std::cout << " " << r;
        }
        std::cout << "\n";
    }
}
