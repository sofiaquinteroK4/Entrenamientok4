# Concurrency Fundamentals — Month 3, Week 1

Days 1-3 are theory: each one has notes below and a demo in `examples/`
that runs every rule. Days 4-5 build `BlockingQueue<T>`, a bounded
queue shared by producer and consumer threads, first with one of each,
then with several.

| Day | Topic | Code |
| --- | --- | --- |
| 1 | `std::thread`: creation, `join`/`detach`, passing arguments | `examples/demo_dia1_thread.cpp` |
| 2 | `std::mutex`: `lock_guard`, `unique_lock`, basic deadlocks | `examples/demo_dia2_mutex.cpp` |
| 3 | `std::condition_variable`: `wait`/`notify`, spurious wakeups | `examples/demo_dia3_condition_variable.cpp` |
| 4 | Producer-consumer: one producer, one consumer, shared queue | `include/concurrency/BlockingQueue.hpp`, `examples/demo_productor_consumidor.cpp` |
| 5 | Several producers/consumers, manual validation, checkpoint | `examples/demo_multi_productor_consumidor.cpp`, `tests/` (4 CTest tests, label `mes3-semana1`) |

## Day 1 — `std::thread`

### Creation

A `std::thread` starts running as soon as it's constructed. It accepts
anything callable, followed by that callable's arguments:

```cpp
std::thread t1(square, 7, std::ref(a));                  // function
std::thread t2(Multiplier{3}, 7, std::ref(b));           // function object
std::thread t3([&c] { c = 100; });                       // lambda
std::thread t4(&Greeter::greet, &greeter, std::ref(d));  // member function + object
```

`std::thread::hardware_concurrency()` says how many threads the hardware
runs at once. It may return 0 (unknown), so it needs a fallback.

### `join` and `detach`

Every `std::thread` that is running a thread must, before its destructor
runs, either:

- **`join()`**: wait for the thread to finish. It also synchronizes:
  after `join()`, everything the thread wrote is visible to the thread
  that joined. That's why the Day 1 demo needs no mutex. Each worker
  writes only its own variable, and `main` reads the results after
  joining.
- **`detach()`**: let it run on its own. Nobody can wait for it any
  more, and it must not use anything that can be destroyed before it
  ends (the creator's local variables, for example).

If neither happens, the destructor calls **`std::terminate()`**. The fix
is RAII, as in Month 1: the demo's `JoiningThread` joins in its
destructor, so an early `return` or an exception can't skip the join.
C++20 adds `std::jthread`, which does the same thing.

`joinable()` is true while a thread is behind the object. It becomes false
after `join()`, after `detach()`, after a move, and for a
default-constructed `std::thread`. Calling `join()` on a thread that
isn't joinable throws `std::system_error`.

`detach()` is rarely the right choice. Since there's no `join`, knowing
when the thread has finished takes extra machinery. The demo uses an
`std::atomic<bool>` flag, which Month 3 covers in detail later. On top of
that, at the end of `main` the detached thread is killed wherever it
happens to be.

### Passing arguments

- **Arguments are copied** into storage owned by the new thread, even
  if the function takes a reference. To pass the real variable, use
  `std::ref(x)`. With a non-const `T&` parameter and no `std::ref`, the
  code doesn't compile. With a `const T&` parameter it compiles, but
  the parameter refers to the thread's copy (the demo prints
  `sees the same object: false`).
- **Move-only arguments** (`std::unique_ptr`) must be passed with
  `std::move`. Ownership then moves into the thread.
- **Dangling pointers.** `std::thread t(f, buffer)`, where `f` takes a
  `std::string` and `buffer` is a local `char[]`, copies the *pointer*.
  The conversion to `std::string` happens later, inside the new thread,
  and the buffer may already be gone. Convert before creating the thread:
  `std::thread t(f, std::string(buffer))`.
- **`std::thread` is move-only.** It can't be copied, but it can be
  moved, so `std::vector<std::thread>` works with `emplace_back`.

## Day 2 — `std::mutex`

### The problem: data races

`++counter` is three steps: read, add, write. When two threads run it at
the same time, both can read the same value and write `value + 1`, so one
increment is lost. `./demo_dia2_mutex race` runs 4 threads × 100000
increments without a mutex, and the total comes out well below 400000
(122468 in one run).

Formally, it's a **data race**: two threads access the same memory
location, at least one of them writes, and nothing orders the two
accesses. A data race is undefined behavior, not just a wrong number.

### `lock_guard`

```cpp
class Counter {
public:
    void increment() {
        std::lock_guard<std::mutex> lock(mutex_); // lock
        ++value_;
    }                                             // unlock, also on exceptions
    int value() const {
        std::lock_guard<std::mutex> lock(mutex_); // reading needs it too
        return value_;
    }
private:
    mutable std::mutex mutex_;                    // mutable: value() is const
    int value_ = 0;
};
```

- Never call `mutex.lock()`/`unlock()` by hand. An exception or an
  early `return` between them leaves the mutex locked forever.
  `lock_guard` is RAII for locks.
- The mutex belongs next to the data it protects, ideally as a private
  member. Then no code can touch the data without going through a
  function that locks.
- Readers must lock too. Reading while another thread writes is also
  a data race.
- Don't return a pointer or reference to protected data. Once the lock
  is released, the caller would be using it without protection.

### `unique_lock`

`unique_lock` does everything `lock_guard` does, and can also:

| Use | How |
| --- | --- |
| Unlock early (don't hold the mutex during slow work) | `lock.unlock(); ... lock.lock();` |
| Try without waiting | `unique_lock lock(m, std::try_to_lock); if (lock.owns_lock())` |
| Create unlocked, lock later | `unique_lock lock(m, std::defer_lock);` |
| Move the lock (e.g. return it from a function) | `return std::unique_lock(m);` |
| Wait on a `condition_variable` (Day 3) | `cv.wait(lock, pred)` |

It costs a little more, because it has to remember whether it currently
holds the mutex. Use `lock_guard` (or `scoped_lock`) unless you need one
of these.

### Deadlocks

A deadlock happens when each thread waits for something another thread
holds, so none of them can move. The basic cases:

1. **Two mutexes locked in opposite orders.** In `transfer(a, b)`, thread
   1 locks A and waits for B while thread 2 locks B and waits for A.
   `./demo_dia2_mutex deadlock` does this and hangs (Ctrl-C to stop).
   Fixes:
   - `std::scoped_lock lock(m1, m2);` (C++17) locks both with a
     deadlock-avoidance algorithm, whatever the argument order. This is
     what `transfer_good` does.
   - Always lock in the same global order (e.g. by account id).
2. **Locking a mutex you already hold.** `std::mutex` isn't recursive, so
   this is undefined behavior, usually a hang. It typically happens when
   a public function that locks calls another public function that also
   locks. The fix is a private helper that assumes the lock is held.
3. **Calling unknown code while holding a lock** (a callback, a virtual
   function). That code may try to lock the same mutex. Keep critical
   sections short and only touch your own data inside them.

## Day 3 — `std::condition_variable`

### `wait` and `notify`

A condition variable lets a thread sleep until another thread says
"something changed". It never carries the information itself. The
information is a normal variable protected by a mutex (the
**condition**), and waiting always means "wait until this condition is
true":

```cpp
// waiting thread                          // notifying thread
std::unique_lock<std::mutex> lock(m);      {
cv.wait(lock, [&] { return ready; });          std::lock_guard<std::mutex> lock(m);
use(data);                                     data = 42;
                                               ready = true;   // change it UNDER the mutex
                                           }
                                           cv.notify_one();    // then notify
```

`cv.wait(lock, pred)` is exactly:

```cpp
while (!pred()) {
    cv.wait(lock); // atomically: unlock + sleep; on wakeup, lock again
}
```

That's why it needs a `unique_lock` and not a `lock_guard`. The mutex
is released while the thread sleeps (so the other thread can change the
condition) and taken again before `wait` returns.

- **`notify_one`** wakes one waiter. Use it when any single waiter can
  handle the change, like one new item in a queue.
- **`notify_all`** wakes every waiter. Use it when the change matters to
  all of them (a start gate, the queue closing) or when waiters wait for
  different conditions on the same `cv` (only the right one should
  proceed). Demo section 2 uses it to release four workers at once.
- Notifying with or without holding the mutex is correct either way.
  Notifying after unlocking avoids waking a thread that immediately
  blocks on the mutex the notifier still holds.
- `wait_for(lock, timeout, pred)` and `wait_until(...)` give up after a
  time limit. They return `pred()`, so `false` means the timeout expired
  (demo section 4).

### Why the predicate is mandatory

1. **Spurious wakeups.** The standard allows `wait` to return with no
   `notify` at all, depending on the OS implementation. Without
   re-checking the condition, the thread would proceed as if it had been
   notified.
2. **Wakeups that are no longer true.** Between the `notify` and the
   moment the woken thread gets the mutex back, another thread may have
   taken the item. With several consumers this happens all the time. Demo
   section 3 has four threads taking turns with `notify_all`, and on
   every turn the three threads that wake up without the turn have to go
   back to sleep: 12 wakeups with the condition still false in that run.
   With an `if` instead of `while`, they would have run out of turn.
3. **Lost wakeups.** A `notify` that arrives before anyone is waiting is
   not stored. Without a condition variable to check, a thread that
   reaches `wait()` after the notify sleeps forever. With the predicate,
   it sees `ready == true` and doesn't sleep.

All three are handled the same way: **always wait in a loop on a
condition protected by the mutex**, which is what `wait(lock, pred)` does.

## Day 4 — Producer-consumer (one and one)

`BlockingQueue<T>` (`include/concurrency/BlockingQueue.hpp`) is the
queue they share:

| Operation | Behavior |
| --- | --- |
| `BlockingQueue(capacity)` | `capacity == 0` throws `std::invalid_argument` (`push` could never succeed) |
| `push(value)` | Blocks while full. Returns `false`, without adding the item, if the queue is closed |
| `pop()` | Blocks while empty and open. Returns the oldest item, or `std::nullopt` once closed **and** empty |
| `close()` | No more pushes, wakes every waiting thread. Calling it twice is fine |
| `size()`, `closed()` | Snapshots, for logs and tests only (see below) |

### Design decisions

- **One mutex, two condition variables.** The mutex protects all the
  state (`items_`, `closed_`). Consumers wait on `not_empty_`, producers
  wait on `not_full_`. With a single `cv`, a `notify_one` meant for a
  consumer could wake a producer instead, which would go back to sleep,
  and the consumer would never hear about it.
- **Bounded.** If the producer is faster, an unbounded queue grows until
  memory runs out. With a capacity, the producer waits for consumers
  (backpressure). The Day 4 demo uses capacity 4 so the trace shows it:
  `producer: queue full, waiting to push 7`.
- **How the consumer knows to stop: `close()` + `std::optional`.** The
  alternative is a special value pushed at the end (a "poison pill" such
  as `-1`). It only works when some value of `T` can never be real data,
  and it needs one pill per consumer. `pop()` returning `std::nullopt`
  works for any `T`, so the consumer loop is just
  `while (auto item = queue.pop()) { ... }`.
- **`close()` doesn't discard items.** `pop()` keeps returning what was
  already queued, and only returns `nullopt` when nothing is left. Work
  the producers finished is never lost.
- **No `if (!queue.empty()) queue.pop()`.** Another thread can take the
  item between the check and the pop. That's why `size()` is only a
  snapshot and there's no public `empty()`. Checking and taking must be
  a single locked operation, which is `pop()`.
- **Unlock before `notify`** in `push`/`pop`, for the reason given on
  Day 3.
- **Not copyable or movable.** It owns a mutex, and threads may be
  waiting inside it. Share it by reference.

### Running it

```bash
./build/mes3/semana1-concurrencia/dia1-5/demo_productor_consumidor          # 20 items, capacity 4
./build/mes3/semana1-concurrencia/dia1-5/demo_productor_consumidor 8 2
```

The last line checks the result: `received 8 of 8 items, in order: yes`.
With one producer and one consumer, FIFO means the consumer sees the
exact order the producer pushed. The interleaving of the trace lines
changes from run to run, and that's expected.

## Day 5 — Several producers and consumers

### What changed, and what didn't

`BlockingQueue` didn't change. It already supported several threads on
each side because of two Day 4 decisions:

1. **`wait` with a predicate.** With 4 consumers, a consumer woken by
   `notify_one` may find that another consumer already took the item.
   The predicate sends it back to sleep instead of popping from an
   empty `deque`.
2. **`notify_all` in `close()`.** Every blocked consumer must find out
   that the queue closed. With `notify_one`, only one would wake up and
   the rest would wait forever. `test_bloqueo.cpp`
   (`close_wakes_every_waiting_consumer`) checks this with 4 consumers.

The new problem is in the code that uses the queue: **who calls
`close()`?** No single producer can, because the others may still be
pushing, and their items would be refused. In the demo, `main` joins all
the producers, then closes, then joins the consumers:

```cpp
for (auto& t : producer_threads) t.join();
queue.close();
for (auto& t : consumer_threads) t.join();
```

(The other option is a counter of active producers, where the last one
to finish closes the queue. Joining in `main` is simpler when `main`
owns all the threads.)

### Manual validation

```bash
./build/mes3/semana1-concurrencia/dia1-5/demo_multi_productor_consumidor              # 3 producers, 4 consumers, 1000 items each, capacity 8
./build/mes3/semana1-concurrencia/dia1-5/demo_multi_productor_consumidor 8 2 500 1    # producers consumers items capacity
```

Each item is `{producer, seq}`. Consumers store what they pop, and
nobody prints during the run, because the `cout` lock would serialize
the threads and hide the concurrency. After the joins, the demo prints
how much each consumer got from each producer, then checks:

| Check | Why it must hold |
| --- | --- |
| 1. Count: consumed == producers × items | Nothing lost |
| 2. Every `{producer, seq}` exactly once | Nothing lost **and** nothing duplicated (two consumers popping the same item) |
| 3. Within one consumer, each producer's `seq` only increases | The queue is FIFO and each producer pushes in order, so one consumer can't see seq 5 before seq 3 from the same producer |

There is **no** global order across consumers: consumer 0 may process
seq 10 before consumer 1 processes seq 9. That's normal for several
consumers, and it's why check 3 is per consumer.

One run:

```
consumer | items | per producer
       0 |   718 |   241   238   239
       1 |   748 |   242   282   224
       2 |   753 |   259   215   279
       3 |   781 |   258   265   258

1. count:        3000 of 3000  OK
2. exactly once: 0 missing, 0 duplicated  OK
3. FIFO order per producer within each consumer:  OK
```

The distribution changes from run to run. The three checks must not.
The exit code is 0 only if all three pass, so CTest also runs the demo
(`queue_demo_multi`, 4 × 4 threads, capacity 2).

### Tests

```bash
cmake -S . -B build
cmake --build build -j
ctest --test-dir build -L mes3-semana1 --output-on-failure
```

| Test | What it checks |
| --- | --- |
| `queue_basico` | Single thread: FIFO, capacity 0 throws, `close` keeps queued items, `push` after `close` is refused, move-only `T` |
| `queue_bloqueo` | `pop` waits for a `push`, `push` waits while full, `close` wakes waiting producers and consumers (all 4 of them) |
| `queue_concurrencia` | Day 4: 1 → 1 with 10000 items keeps the exact order. Day 5: the three checks above for 1→1, 4→1, 1→4, 4→4 (capacity 1) and 8→3, 5 repetitions each |
| `queue_demo_multi` | The Day 5 demo with its own validation |

Each test has a 60 s `TIMEOUT`. A deadlock makes a test hang, not fail,
and the timeout turns it into a failure.

Limits of these tests: a concurrency bug may only show up in some
interleavings, so passing many times doesn't prove the code is correct.
`test_bloqueo` relies on 50 ms sleeps to "see" that a thread is blocked.
On a very slow machine it could miss a bug, but it can't fail when the
queue is correct.

### ThreadSanitizer

A data race can give the right answer by luck. ThreadSanitizer (TSan)
instruments every memory access and reports races when they happen,
even if the result came out right. It can't be combined with ASan, so it
has its own option and its own build directory:

```bash
cmake -S . -B build-tsan -DENABLE_TSAN=ON
cmake --build build-tsan -j
ctest --test-dir build-tsan -L mes3-semana1 --output-on-failure
```

All the week's tests and demos run under TSan with no warnings.
`./build-tsan/mes3/semana1-concurrencia/dia1-5/demo_dia2_mutex race`
shows what a report looks like: `WARNING: ThreadSanitizer: data race`,
with both stack traces (the unprotected `++counter` from two threads).

### Checkpoint

Commit the week from the repo root:

```bash
git add CMakeLists.txt README.md mes3/
git commit -m "Month 3 Week 1: concurrency fundamentals + producer-consumer"
git push
```
