// Demo: RingBuffer with both overflow policies, printing the slots so
// the wraparound is visible. The real checks are in tests/.

#include "ringbuffer/RingBuffer.hpp"

#include <iostream>
#include <string>

using ringbuffer::OverflowPolicy;
using ringbuffer::PushResult;
using ringbuffer::RingBuffer;

namespace {

const char* to_string(PushResult result) {
    switch (result) {
    case PushResult::stored:
        return "stored";
    case PushResult::rejected:
        return "rejected";
    case PushResult::overwrote_oldest:
        return "overwrote_oldest";
    }
    return "?";
}

// Prints the contents oldest -> newest.
template <typename Buffer>
void show(const Buffer& buffer) {
    std::cout << "    [";
    for (std::size_t i = 0; i < buffer.size(); ++i) {
        std::cout << (i == 0 ? "" : " ") << buffer.at(i);
    }
    std::cout << "]  size " << buffer.size() << "/" << buffer.capacity()
              << (buffer.full() ? " (full)" : "") << "\n";
}

template <typename Buffer>
void push_and_show(Buffer& buffer, int value) {
    const PushResult result = buffer.push(value);
    std::cout << "  push(" << value << ") -> " << to_string(result) << "\n";
    show(buffer);
}

} // namespace

int main() {
    std::cout << "--- Reject policy (default): RingBuffer<int, 3> ---\n";
    RingBuffer<int, 3> reject;
    for (int i = 1; i <= 4; ++i) {
        push_and_show(reject, i);
    }
    std::cout << "  pop() removes " << reject.front() << "\n";
    reject.pop();
    show(reject);
    push_and_show(reject, 5); // wraps around to the freed slot

    std::cout << "\n--- Overwrite policy: a log keeping the last 3 entries ---\n";
    RingBuffer<int, 3, OverflowPolicy::overwrite_oldest> log;
    for (int i = 1; i <= 5; ++i) {
        push_and_show(log, i);
    }

    std::cout << "\n--- Capacity is part of the type ---\n";
    std::cout << "  RingBuffer<int, 3>::capacity()   = " << RingBuffer<int, 3>::capacity() << "\n";
    std::cout << "  sizeof(RingBuffer<int, 3>)       = " << sizeof(RingBuffer<int, 3>) << " bytes\n";
    std::cout << "  sizeof(RingBuffer<int, 64>)      = " << sizeof(RingBuffer<int, 64>) << " bytes\n";
}
