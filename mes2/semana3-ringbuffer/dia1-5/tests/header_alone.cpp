// Build check, not a runtime test: compiled as part of the tests build,
// so the build fails if any of this is false.
//
// 1. The header is self-contained: it's the first and only include, so
//    it can't rely on something another header happened to include.
// 2. Every member function compiles. Normally a class template's members
//    are only instantiated when used (Week 1, Day 2); an explicit
//    instantiation compiles all of them, with the project's warnings.

#include "ringbuffer/RingBuffer.hpp"

template class ringbuffer::RingBuffer<int, 4>;
template class ringbuffer::RingBuffer<int, 1, ringbuffer::OverflowPolicy::overwrite_oldest>;
