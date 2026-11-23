// Uses the installed ringbuffer. Exits with 0 if it works as expected;
// the CTest test that builds this checks the exit code.

#include <ringbuffer/RingBuffer.hpp>

#include <string>

int main() {
    ringbuffer::RingBuffer<std::string, 2, ringbuffer::OverflowPolicy::overwrite_oldest> log;
    (void)log.push("first");
    (void)log.push("second");
    const auto result = log.push("third");

    const bool ok = result == ringbuffer::PushResult::overwrote_oldest &&
                    log.front() == "second" && log.back() == "third";
    return ok ? 0 : 1;
}
