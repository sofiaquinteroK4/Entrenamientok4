# Thread-Safe Queue — Month 3, Week 2

Day 1 is theory (`std::atomic`), with notes below and a demo in
`examples/`. Days 2-5 build `ThreadSafeQueue<T>`: an **unbounded** queue
shared by any number of threads, with a blocking `pop()`, a
non-blocking `try_pop()`, and a clean shutdown.

How it differs from Week 1's `BlockingQueue<T>`: that one is bounded
(`push()` blocks when it's full, which gives backpressure). This one
has no capacity, so `push()` never blocks; only consumers wait. The
week's focus is the interface (`try_pop`, `empty`) and, on Day 5,
shutting the queue down so no thread stays blocked.

| Day | Topic | Code |
| --- | --- | --- |
| 1 | `std::atomic`: atomic operations, when a mutex isn't needed | `examples/demo_dia1_atomic.cpp` |
| 2 | `ThreadSafeQueue<T>` interface: `push`, blocking `pop`, `try_pop`, `empty` | `include/concurrency/ThreadSafeQueue.hpp` |
| 3 | `push`/`pop` with `std::mutex` + `std::condition_variable` | same header |
| 4 | Manual tests: many threads pushing and popping at once | `examples/demo_dia4_stress.cpp`, `examples/validation.hpp` |
| 5 | Clean shutdown (`close()`), tests, checkpoint | `examples/demo_dia5_shutdown.cpp`, `tests/` (5 CTest tests, label `mes3-semana2`) |

## Day 1 — `std::atomic`

### The problem, again

Week 1, Day 2: `++counter` from several threads is a data race, because
it's three steps (read, add, write) and two threads can interleave them.
The fix there was a mutex. For a single `int`, there's a lighter one.

### Atomic operations

`std::atomic<T>` makes each operation on the variable **indivisible**:
no other thread can see it half done, or slip in between its read and
its write. Atomic accesses from several threads are never a data race.

| Operation | What it does in one indivisible step |
| --- | --- |
| `load()` / `store(v)` | read / write (also `x` and `x = v`) |
| `fetch_add(n)` / `fetch_sub(n)` | add / subtract, return the old value (also `++x`, `x += n`) |
| `exchange(v)` | write `v`, return the old value |
| `compare_exchange_weak/strong(expected, desired)` | if the value is `expected`, write `desired` and return `true`; otherwise load the current value into `expected` and return `false` |

`compare_exchange` (CAS) is the building block for any update that has
no ready-made operation. There's no `fetch_max`, so the demo builds it
with the usual loop:

```cpp
void update_max(std::atomic<int>& max_value, int candidate) {
    int current = max_value.load();
    while (candidate > current &&
           !max_value.compare_exchange_weak(current, candidate)) {
        // another thread changed it: `current` now has the fresh value
    }
}
```

`weak` may fail spuriously (even when the value matched), which is
harmless inside a loop and cheaper on some CPUs. Outside a loop, use
`strong`.

`is_lock_free()` says whether the hardware does it with real atomic
instructions. For `int`, `bool` and pointers it practically always does;
for a large struct, `std::atomic<T>` falls back to a hidden lock.

### Is it faster?

`./demo_dia1_atomic race` (4 threads × 200000 increments, Apple Silicon,
Debug build; times vary between runs):

```
int (race)          : 214647 / 800000  WRONG  (0 ms)
int + mutex         : 800000 / 800000  ok  (21 ms)
atomic<int>         : 800000 / 800000  ok  (10 ms)
atomic<int> relaxed : 800000 / 800000  ok  (10 ms)
```

The atomic is about twice as fast as the mutex here, and both are far
slower than the broken version: all four threads fight over the same
cache line. The lesson is that sharing a hot variable is expensive no
matter what tool you use, not that atomics are free.

### When a mutex isn't needed

When the shared state is **one variable**, and each thing a thread does
to it is **one operation** from the table above:

- **Counters and statistics:** `requests.fetch_add(1)`.
- **Stop flags:** `std::atomic<bool> stop`. One thread does
  `stop.store(true)`, the worker checks `while (!stop.load())`. With a
  plain `bool`, it's a data race, and the compiler may legally read it
  once and loop forever.
- **"Was it already done?":** `if (!initialized.exchange(true)) init();`
  runs `init()` exactly once.

### When a mutex is still needed

- **An invariant across several variables.** Section 4 of the demo
  keeps `a + b == 1000` and moves 1 from `a` to `b`. Each one is atomic,
  so there's no data race, yet a reader running between the two steps
  sees a total of 999: it happened 322576 times in one run. With one
  mutex around both, it happens 0 times. Atomic variables don't make a
  group of operations atomic.
- **Check-then-act.** `if (x.load() > 0) x.fetch_sub(1);` can go below 0:
  two threads both see 1, then both subtract. Either it fits in one CAS
  loop, or it needs a mutex.
- **Anything that isn't a single small value,** like a container.
  `std::atomic<std::deque<T>>` doesn't exist in any useful form. That's
  why `ThreadSafeQueue` (Days 2-5) needs a mutex: the deque, plus "is it
  empty?", plus "remove the front" have to change as one step.
- **Waiting.** A thread that waits for a condition needs a
  `condition_variable`, and that only works with a mutex. (C++20 adds
  `atomic::wait()`, but this repo is C++17.)

A rule of thumb: if you have to explain *why* the atomic version is
correct, the mutex version is probably the right one.

### `memory_order`, briefly

Every atomic operation takes an optional memory order. It says what an
atomic access guarantees about the **other** memory around it.

- **`seq_cst`** (the default): all threads see all atomic operations in
  one single order. The easiest to reason about. Use it unless there's a
  measured reason not to.
- **`relaxed`:** only the operation itself is atomic, it orders nothing
  else. Right for a pure counter, where no other data depends on it
  (`fetch_add(1, std::memory_order_relaxed)` in the demo). Here it
  wasn't faster than `seq_cst`: on ARM and x86 an atomic add costs about
  the same either way.
- **`release` / `acquire`:** a thread writes data, then
  `ready.store(true, release)`; a thread that sees
  `ready.load(acquire) == true` also sees that data. It's how a flag
  "publishes" other non-atomic writes, and what a mutex does internally.

This week only uses the default. The rest is for a later week.

### The demo

```bash
./build/mes3/semana2-threadsafe-queue/dia1-5/demo_dia1_atomic        # safe versions
./build/mes3/semana2-threadsafe-queue/dia1-5/demo_dia1_atomic race   # + the plain-int counter
```

1. A counter: plain `int` (only with `race`), `int` + mutex,
   `atomic<int>`, and `atomic<int>` with `relaxed`.
2. A stop flag that ends a worker thread.
3. An atomic maximum with `compare_exchange_weak`, and `exchange`.
4. The two-variable invariant: two atomics (broken) vs one mutex.

Under ThreadSanitizer (see the [root README](../../README.md)), the
default run reports nothing. Section 4's broken total isn't a data race
(every access is atomic), so TSan rightly stays quiet about it: it's a
logic bug that no tool catches for you. With `race`, TSan reports
`WARNING: ThreadSanitizer: data race` on the `++counter` line and the
program exits with an error.

## Day 2 — Interface design

```cpp
namespace concurrency {
template <typename T>
class ThreadSafeQueue {
public:
    ThreadSafeQueue() = default;
    ThreadSafeQueue(const ThreadSafeQueue&) = delete;            // and no move
    ThreadSafeQueue& operator=(const ThreadSafeQueue&) = delete;

    bool push(T value);              // never blocks; false if closed (Day 5)
    std::optional<T> pop();          // blocks while empty; nullopt = closed and drained
    std::optional<T> try_pop();      // never blocks; nullopt = empty right now
    void close();                    // Day 5: shutdown

    bool empty() const;              // snapshots
    std::size_t size() const;
    bool closed() const;
};
}
```

### Design decisions

- **`pop()` returns the item, no `front()` + `pop()` pair.**
  `std::queue` splits them, and with threads that's a race: between
  `q.front()` and `q.pop()`, another thread can pop, so you remove an
  item you never looked at. Here one call checks, takes and removes the
  item under one lock.
- **`std::optional<T>` instead of `bool try_pop(T& out)`.** Both work.
  `optional` doesn't need `T` to be default-constructible (there's no
  "empty `out`" to pass in), and it reads naturally in a loop:
  `while (auto item = q.pop())`. Same type for `pop()`, so both say
  "nothing" the same way.
- **What `nullopt` means differs:** from `try_pop()`, "empty right now,
  maybe more later". From `pop()`, "closed and empty, nothing will ever
  come": that's the consumer's signal to stop (Day 5).
- **`empty()` and `size()` are snapshots.** By the time the caller reads
  the answer, it may already be false. `if (!q.empty()) q.pop();` can
  block forever (another consumer took the last item in between). For
  "take one if there is one", the safe call is `try_pop()`.
- **`push(T value)` by value, then moved in.** One signature covers
  both copies and moves (`push(x)` copies into the parameter,
  `push(std::move(x))` moves), and move-only types like
  `std::unique_ptr` work.
- **Unbounded.** `push()` never blocks, so producers never wait. The
  trade-off: a producer faster than its consumers grows the queue
  without limit. Week 1's bounded `BlockingQueue` is the answer when
  that matters (backpressure).
- **Not copyable, not movable.** It owns a mutex, and other threads may
  be waiting on it. Threads share it by reference, and it must outlive
  them (see Day 5).

## Day 3 — Implementation

The whole state is a `std::deque<T>` plus `bool closed_`, protected by
one `std::mutex`. One `std::condition_variable`, `not_empty_`, is where
consumers wait. Producers never wait, so they need none.

```cpp
bool push(T value) {
    {
        std::lock_guard<std::mutex> lock(mutex_);
        if (closed_) return false;
        items_.push_back(std::move(value));
    }
    not_empty_.notify_one();   // after unlocking
    return true;
}

std::optional<T> pop() {
    std::unique_lock<std::mutex> lock(mutex_);
    not_empty_.wait(lock, [this] { return closed_ || !items_.empty(); });
    if (items_.empty()) return std::nullopt;   // closed and drained
    std::optional<T> value(std::move(items_.front()));
    items_.pop_front();
    return value;
}
```

- **`wait` with a predicate,** as in Week 1, Day 3. It handles spurious
  wakeups, and with several consumers it also handles "woken, but
  another thread got the item first": the predicate is false again, so
  it goes back to sleep. With a single `if (...) wait()`, that consumer
  would return `nullopt` as if the queue were closed, and stop early
  (see "How we know the tests are useful").
- **`notify_one` in `push()`:** one item can feed only one consumer,
  so waking all of them would just make the rest go back to sleep.
- **Notify after unlocking:** the woken consumer can take the mutex
  right away instead of blocking on it again. It's correct either way;
  the order doesn't matter for correctness because the predicate is
  checked under the mutex.
- **`unique_lock` in `pop()`, `lock_guard` elsewhere:** `wait()` needs
  to unlock and relock, which `lock_guard` can't do.
- **`try_pop()` is `pop()` without the wait.**
- **`mutable std::mutex`:** `empty()`, `size()` and `closed()` are
  `const`, but they still have to lock.

Day 3 alone (without `closed_`) had no way to stop a consumer blocked in
`pop()`. Day 4 works around that, and Day 5 fixes it.

## Day 4 — Manual tests with many threads

```bash
./build/mes3/semana2-threadsafe-queue/dia1-5/demo_dia4_stress              # 4 producers, 4 consumers, 10000 items each
./build/mes3/semana2-threadsafe-queue/dia1-5/demo_dia4_stress 8 2 50000    # producers consumers items
```

Consumers start before producers, so pushes and pops overlap from the
first item. Even-numbered consumers use the blocking `pop()`; odd ones
poll with `try_pop()` and `yield()` when it's empty. Both kinds compete
for the same items. Nobody prints during the run (the `cout` lock would
serialize the threads). After the joins, `validation.hpp` checks the
same three things as Week 1, Day 5:

| Check | Why it must hold |
| --- | --- |
| 1. Count: consumed == producers × items | Nothing lost |
| 2. Every `{producer, seq}` exactly once | Nothing lost **and** nothing popped twice |
| 3. Within one consumer, each producer's `seq` only increases | The queue is FIFO and each producer pushes in order |

plus "the queue is empty at the end". The exit code is 0 only if all
pass.

One run:

```
4 producers, 4 consumers (even = pop, odd = try_pop), 10000 items each, 24 ms

consumer | items | per producer
       0 |  9701 |  2622  2345  2350  2384
       1 |  9820 |  2398  2447  2465  2510
       2 | 10137 |  2384  2710  2528  2515
       3 | 10342 |  2596  2498  2657  2591

1. count:        40000 of 40000  OK
2. exactly once: 0 missing, 0 duplicated  OK
3. FIFO order per producer within each consumer:  OK
4. queue empty at the end:  OK
```

The split between consumers changes every run. The checks must not.

### Stopping consumers without `close()`: the poison pill

On Day 4 the queue can't be closed, and a consumer blocked in `pop()`
never wakes up by itself. The classic workaround: after every producer
finishes, push one special item (`{-1, -1}`) **per consumer**. Each
consumer stops at its first pill.

It works (the run above uses it), but:

- `main` must know exactly how many consumers there are. One pill too
  few and a consumer blocks forever; one too many and it's left in the
  queue.
- The item type needs a "special" value that no real item can have.
  For `int` or `std::string` there may be none.
- Nothing stops a producer from pushing after the pills, and those
  items are never consumed.
- `try_pop()` consumers busy-wait (burning a core) until their pill
  arrives.

## Day 5 — Clean shutdown

### `close()`

```cpp
void close() {
    {
        std::lock_guard<std::mutex> lock(mutex_);
        closed_ = true;
    }
    not_empty_.notify_all();
}
```

After `close()`:

| Call | Result |
| --- | --- |
| `push(x)` | `false`, item not added |
| `pop()` on a non-empty queue | the next item (closing doesn't throw away what was pushed) |
| `pop()` on an empty queue | `std::nullopt` right away, no waiting |
| a thread already blocked in `pop()` | wakes up and returns `std::nullopt` (or an item, if there is one) |
| `try_pop()` | as before: an item or `nullopt` |
| `close()` again | nothing |

So the consumer loop needs no special item and no count:

```cpp
while (auto item = queue.pop()) {
    process(*item);
}
// here: closed, and everything was processed
```

### Three details that make it correct

1. **`notify_all`, not `notify_one`.** Every blocked consumer has to
   find out. With `notify_one`, one wakes up and the rest sleep forever.
2. **`closed_` changes under the mutex,** even though it's a single
   `bool` (Day 1 would suggest `std::atomic<bool>`). A consumer checks
   the predicate and goes to sleep **while holding the mutex**, as one
   step. If `close()` could set the flag without the mutex, it could run
   between the check ("not closed, empty") and the sleep: the notify
   arrives when nobody is waiting yet, and the consumer then sleeps
   forever. That's a **lost wakeup**. Here, the condition a thread waits
   on is shared state, and a mutex is required (Day 1: "Waiting").
3. **The predicate includes `closed_`,** and `pop()` returns `nullopt`
   only when the deque is empty too. That's what makes consumers drain
   the queue before stopping.

Why not just Day 1's `std::atomic<bool> stop`? A consumer blocked in
`pop()` is asleep inside `wait()`: it never gets to check a flag outside
the queue. The stop signal has to live inside the queue, under its
mutex, and come with a notify.

### Shutdown order

```cpp
for (auto& t : producer_threads) t.join();   // 1. no more pushes
queue.close();                               // 2. close
for (auto& t : consumer_threads) t.join();   // 3. consumers drain and exit
// 4. now the queue can be destroyed
```

- Closing before the producers finish would refuse their remaining
  items (`push()` returns `false`).
- Joining the consumers before closing would hang: they're waiting for
  items that will never come.
- The queue must outlive every thread that uses it. Destroying it with
  a thread still inside `pop()` is undefined behavior (it waits on a
  destroyed condition variable). That's why `close()` + `join()` come
  before the destructor, and why the destructor doesn't try to do it
  itself: it can't join threads it doesn't own.

`close()` drains: queued items are still delivered. If a program needs
to stop **now** and throw away the rest, consumers can check their own
flag after each item, or the queue could get a `clear()`. This queue
only offers the drain, which loses nothing.

### The demo

```bash
./build/mes3/semana2-threadsafe-queue/dia1-5/demo_dia5_shutdown              # 4 producers, 4 consumers, 10000 items each
```

One run:

```
1. 4 consumers blocked on an empty queue, then close()
   finished before close: 0, after: 4 (joined 136 us after close)  OK

2. 5 items queued, close(), then 2 consumers start
   popped 5 items, sum 15 (expected 5 and 15)  OK

3. push / try_pop / pop after close()
   push refused: true, try_pop: 7, then try_pop/pop: nullopt  OK

4. 4 producers, 4 consumers, 10000 items each, stopped with close()
consumer | items | per producer
       0 | 10577 |  2684  2626  2663  2604
       1 |  9814 |  2454  2459  2552  2349
       2 | 10027 |  2540  2453  2449  2585
       3 |  9582 |  2322  2462  2336  2462

1. count:        40000 of 40000  OK
2. exactly once: 0 missing, 0 duplicated  OK
3. FIFO order per producer within each consumer:  OK

all scenarios OK
```

Scenario 4 is Day 4's run with `close()` instead of poison pills. The
consumer loop is just `while (auto item = queue.pop())`.

### Tests

```bash
cmake -S . -B build
cmake --build build -j
ctest --test-dir build -L mes3-semana2 --output-on-failure
```

| Test | What it checks |
| --- | --- |
| `tsqueue_basico` | Single thread: empty on creation, FIFO, `try_pop` on empty, `pop`/`try_pop` share the order, move-only `T`, `close` keeps queued items, `push` after `close` refused, `close` twice, not copyable/movable (`static_assert`) |
| `tsqueue_cierre` | `pop` waits for a `push`; `push` never blocks (100000 with no consumer); `close` wakes all 4 blocked consumers; blocked consumers drain before stopping; `close` from another thread; `close` racing with consumers starting (500 rounds, no sleeps) |
| `tsqueue_concurrencia` | 1 → 1 keeps the exact order (20000 items); a consumer woken in `pop()` whose item was stolen by `try_pop()` waits again instead of quitting; the three checks for 4→1, 1→4, 4→4, 8→3 with `pop`, 4→4 with `try_pop`, 4→4 mixed; 5 repetitions each |
| `tsqueue_demo_stress` | The Day 4 demo (poison pills) with its own validation |
| `tsqueue_demo_shutdown` | The Day 5 demo (4 scenarios) with its own validation |

Each test has a 60 s `TIMEOUT`: a consumer that `close()` fails to wake
makes a test hang, and the timeout turns that into a failure.

### How we know the tests are useful

Each bug was injected into a copy of the header, one at a time:

| Bug injected | Caught by |
| --- | --- |
| `close()` uses `notify_one` | `tsqueue_cierre` (timeout), `tsqueue_demo_shutdown` |
| `close()` doesn't notify at all | `tsqueue_cierre` (timeout), `tsqueue_demo_shutdown` |
| `pop()`'s predicate ignores `closed_` (waits forever after close) | `tsqueue_basico`, `tsqueue_cierre`, `tsqueue_concurrencia`, `tsqueue_demo_shutdown` |
| `push()` doesn't check `closed_` | `tsqueue_basico`, `tsqueue_demo_shutdown` |
| `try_pop()` takes from the back | `tsqueue_basico`, `tsqueue_concurrencia`, `tsqueue_demo_stress` |
| `try_pop()` without the lock | `tsqueue_concurrencia`, `tsqueue_demo_stress` |
| `pop()` uses `if` instead of the predicate loop | At first, **nothing**. Added `woken_consumer_can_lose_the_item` to `tsqueue_concurrencia`, which now fails 3 of 3 runs |

The `if` case is the interesting one. It didn't crash or lose items: a
consumer woken by `notify_one` found its item stolen by a `try_pop()`
thread, fell into `if (items_.empty()) return std::nullopt;`, and quit as
if the queue were closed. The other threads consumed everything, so the
count checks passed. The new test has consumers blocked in `pop()`,
`try_pop()` "thieves" spinning, and a slow producer, and it checks that
`pop()` returns `nullopt` only once the queue is closed.

Limits: a concurrency bug may only show up in some interleavings, so
passing many times doesn't prove the code correct. `tsqueue_cierre`
relies on 50 ms sleeps to "see" that a thread is blocked: on a very slow
machine it could miss a bug, but it can't fail when the queue is
correct.

### ThreadSanitizer

```bash
cmake -S . -B build-tsan -DENABLE_TSAN=ON
cmake --build build-tsan -j
ctest --test-dir build-tsan -L mes3-semana2 --output-on-failure
```

All 5 tests and the three demos run under TSan with no warnings (the
Day 1 demo only reports with `race`, on purpose).

### Checkpoint

From the repo root:

```bash
git add CMakeLists.txt README.md mes3/semana2-threadsafe-queue/
git commit -m "Month 3 Week 2: thread-safe queue"
```
