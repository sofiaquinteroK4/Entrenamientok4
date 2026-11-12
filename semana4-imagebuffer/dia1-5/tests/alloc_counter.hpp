#pragma once

// Counts live heap arrays, so a test can assert that every new[] had
// its matching delete[].
//
// Why: on macOS, `leaks` scans memory conservatively (a stale copy of a
// pointer left on the stack makes a leaked block look "still reachable")
// and Apple's ASan has no LeakSanitizer, so a move assignment that
// overwrites data_ without freeing the old block slipped past both there.
// On Linux, valgrind and LeakSanitizer do catch it. The counter is still
// useful everywhere: it's exact, and it flags the leak right away in the
// specific test instead of at exit.
//
// Under valgrind, run with --soname-synonyms=somalloc=nouserintercepts,
// or valgrind replaces these operators with its own and the counter
// stays at 0 (see tests/CMakeLists.txt).
//
// It works by replacing the global array operator new[]/delete[], which
// is what ImageBuffer uses. The replacements are real (non-inline)
// definitions, so include this header from exactly ONE .cpp file per
// test executable.

#include <cstddef>
#include <cstdlib>
#include <new>

namespace alloc_counter {
inline std::size_t live_arrays = 0;
} // namespace alloc_counter

void* operator new[](std::size_t size) {
    void* p = std::malloc(size > 0 ? size : 1);
    if (p == nullptr) {
        throw std::bad_alloc();
    }
    ++alloc_counter::live_arrays;
    return p;
}

void operator delete[](void* p) noexcept {
    if (p != nullptr) {
        --alloc_counter::live_arrays;
        std::free(p);
    }
}

void operator delete[](void* p, std::size_t) noexcept {
    operator delete[](p);
}
