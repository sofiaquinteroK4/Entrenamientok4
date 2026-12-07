# Thread Pool Skeleton — Month 3, Week 3

A `ThreadPool` starts N worker threads once and reuses them for every
task, instead of creating a thread per task. `submit(f, args...)` queues
a call and returns a `std::future` for its result. The pool is built on
Week 2's `ThreadSafeQueue`: the workers are its consumers, `submit` is
its producer, and `close()` is how the pool shuts down.

| Day | Topic | Code |
| --- | --- | --- |
| 1 | Interface: constructor with N threads, `submit` returning a `future` | `include/threadpool/ThreadPool.hpp` |
| 2 | Workers' life cycle: a loop that consumes from the `ThreadSafeQueue` | same header, `examples/demo_dia2_workers.cpp` |
| 3 | `std::packaged_task` + `std::future` to return results | same header, `examples/demo_dia3_futures.cpp` |
| 4 | Simple tasks (sums), checking every future's value | `examples/demo_dia4_sums.cpp`, `tests/` |
| 5 | Correct shutdown (wait for the workers), checkpoint | `examples/demo_dia5_shutdown.cpp`, `tests/` (6 CTest tests, label `mes3-semana3`) |

## Day 1 — Interface design

```cpp
namespace threadpool {
class ThreadPool {
public:
    static std::size_t default_thread_count() noexcept;

    explicit ThreadPool(std::size_t threads = 0);   // 0 = default_thread_count()
    ~ThreadPool();                                  // = shutdown()
    ThreadPool(const ThreadPool&) = delete;         // and no move
    ThreadPool& operator=(const ThreadPool&) = delete;

    template <typename F, typename... Args>
    auto submit(F&& f, Args&&... args)
        -> std::future<std::invoke_result_t<std::decay_t<F>, std::decay_t<Args>...>>;

    void shutdown();                                // Day 5
    std::size_t size() const noexcept;              // number of workers
};
}
```

### Design decisions

- **Threads are created once, in the constructor.** Creating a thread
  costs far more than running a small task (a system call, a stack). A
  pool pays that cost N times, at startup, and then only queues work.
- **`explicit`, and 0 means "one per hardware thread".**
  `hardware_concurrency()` may return 0 ("unknown"), so
  `default_thread_count()` falls back to 2. `explicit` stops
  `ThreadPool pool = 4;` and accidental conversions.
- **`submit` returns `std::future<R>`, where `R` is whatever `f(args...)`
  returns.** `std::invoke_result_t` computes `R` at compile time, so
  `submit(square, 7)` is a `future<int>` and a lambda with no `return` is
  a `future<void>`. One pool, any return type.
- **Arguments are stored by value, like `std::thread`.** The task runs
  later, on another thread, so references to the caller's locals could
  dangle. To pass by reference, ask for it: `std::ref(x)` (and keep `x`
  alive until the future is ready). Move-only arguments
  (`std::unique_ptr`) are moved in.
- **Errors come back through the future.** If the task throws,
  `future.get()` rethrows the same exception in the caller. The worker
  doesn't see it and keeps running.
- **Not copyable, not movable.** The workers capture `this`. A copy or a
  move would leave them running against the old object.
- **What `submit` doesn't do: priorities, cancellation, or waiting for
  "all tasks".** To wait for a batch, keep its futures and `get()` them
  (Day 4). It's a skeleton.

## Day 2 — The workers' life cycle

Each worker runs one function for its whole life:

```cpp
void worker_loop() {
    while (auto task = tasks_.pop()) {
        (*task)();
    }
}
```

That's the Week 2 consumer loop, unchanged. Each state of a worker
comes from the queue:

| Worker state | Why |
| --- | --- |
| Asleep, using no CPU | `pop()` waits on the condition variable while the queue is empty |
| Running a task | `pop()` returned one; the mutex is **not** held while it runs, so other workers keep popping |
| Exiting | `pop()` returned `nullopt`: the queue is closed **and** empty (Day 5) |

No `std::atomic<bool> stop` is needed (Week 2, Day 5: a worker asleep
in `pop()` would never see it). The queue's `close()` is the stop
signal, and it wakes the sleepers.

The workers are created in the constructor. If creating one fails
(`std::system_error`), the constructor stops the ones already running
before rethrowing: the destructor doesn't run for a half-built object,
and a joinable `std::thread` destroyed without `join()` calls
`std::terminate`.

```bash
./build/mes3/semana3-threadpool/dia1-5/pool_demo_dia2_workers         # 3 workers, 9 tasks of 50 ms
./build/mes3/semana3-threadpool/dia1-5/pool_demo_dia2_workers 4 20    # threads tasks
```

One run:

```
pool started with 3 workers
submitted 9 tasks (submit returned at once: 0 ms)

task | worker
  0  |   0
  1  |   1
  2  |   2
  3  |   1
  4  |   0
  5  |   2
  6  |   2
  7  |   0
  8  |   1

distinct workers used: 3 (pool size 3)
elapsed: 170 ms (serial would be ~450 ms; 3 in parallel ~150 ms)
pool destroyed: every worker joined
```

Only 3 thread ids appear for 9 tasks, so the workers are reused. 9 tasks
of 50 ms take about 150 ms, not 450, so 3 run at a time. `submit`
returns immediately: it only queues.

## Day 3 — `std::packaged_task` + `std::future`

```cpp
template <typename F, typename... Args>
auto submit(F&& f, Args&&... args) -> std::future<R> {
    // 1. Bind the call: the function and its arguments, by value.
    auto bound = [fn = std::forward<F>(f),
                  tuple = std::make_tuple(std::forward<Args>(args)...)]() mutable -> R {
        return std::apply(std::move(fn), std::move(tuple));
    };
    // 2. Wrap it in a packaged_task and take its future.
    auto task = std::make_shared<std::packaged_task<R()>>(std::move(bound));
    std::future<R> result = task->get_future();
    // 3. Queue a void() wrapper. Refused = pool shut down.
    if (!tasks_.push([task] { (*task)(); })) throw std::runtime_error("...");
    return result;
}
```

### The pieces

- **`std::packaged_task<R()>`** wraps a callable. Calling it runs the
  callable and stores the result, **or the exception it threw**, in a
  shared state.
- **`std::future<R>`** (from `get_future()`) is the other end of that
  shared state. `get()` waits until the task has run, then returns the
  value or rethrows the exception. It can be called only once.
- **The synchronization comes for free.** Storing the result and
  `get()` returning it are synchronized, so whatever the task wrote
  before finishing is visible to the thread that called `get()`. That's
  why the Day 3 demo can read `acc.total` after `get()` without a
  mutex.

### Why `shared_ptr<packaged_task>` inside `std::function<void()>`

The queue holds a single type, but every task has its own `R`. A
`std::function<void()>` erases it: it can hold any callable that takes
nothing. The wrapper `[task] { (*task)(); }` returns nothing, because
the result goes into the future's shared state, not through the queue.

The catch: `std::function` requires a **copyable** callable, and
`packaged_task` is move-only. Holding it through a `shared_ptr` makes the
wrapper copyable (copying it copies the pointer). That costs one extra
heap allocation per task.

The next step, not done here, would be a move-only `Task` class with
its own type erasure (or C++23's `std::move_only_function`), which could
hold the `packaged_task` directly.

### Binding the arguments

The lambda stores `f` and a `std::tuple` of the arguments, by value
(`std::make_tuple` decays them, and turns `std::ref(x)` back into `x&`).
When the task runs, `std::apply` unpacks the tuple into the call. It
uses `std::invoke` rules, so member functions work too:
`submit(&Accumulator::add, &acc, 42)`. The lambda is `mutable` so it
can move its stored arguments into the call (a move-only argument has
to be moved, not copied).

### What happens with an exception

`packaged_task` catches anything the task throws and stores it in the
future. So `worker_loop` never sees an exception, and one failing task
can't kill a worker. Without `packaged_task`, an exception escaping
`worker_loop` would reach the top of the thread's function and call
`std::terminate`.

A `packaged_task` destroyed without being called breaks its promise:
`future.get()` throws `std::future_error` with `broken_promise`. Day 5's
shutdown runs every queued task, so a future from a successful `submit`
always gets a value.

```bash
./build/mes3/semana3-threadpool/dia1-5/pool_demo_dia3_futures
```

One run:

```
1. Return types
  int:    49
  string: hello from a worker
  void:   finished

2. Arguments
  by value (sum 1..100): 5050
  by reference: acc.total = 50 (42 + 8)
  move-only unique_ptr: 50 (the caller's pointer is now null)

3. Exceptions
  future.get() rethrew: "task failed"
  next task after the failure: 81

4. packaged_task + future by hand
  result.get() = 144 (waits until the task stores it)
  task destroyed without running: future_error (broken_promise)
```

## Day 4 — Simple tasks, checked results

```bash
./build/mes3/semana3-threadpool/dia1-5/pool_demo_dia4_sums                 # 4 threads, 1..10000000, 16 chunks
./build/mes3/semana3-threadpool/dia1-5/pool_demo_dia4_sums 8 50000000 64   # threads n chunks
```

1. **Chunked sum of 1..n.** Each task sums its own range of a shared
   vector and returns the partial sum. Main adds the futures. Compared
   with `std::accumulate` on one thread and with `n(n+1)/2`. The tasks
   only **read** the vector, and nobody writes it while they run, so
   sharing it needs no mutex.
2. **1000 tiny tasks, task i returns i²:** every future must hold its
   own task's value (no mix-ups), and the total must match the formula.

One run:

```
1. sum of 1..10000000 in 16 tasks on 4 threads
   formula n(n+1)/2: 50000005000000
   std::accumulate:  50000005000000  (31 ms)
   pool:             50000005000000  (10 ms)  OK

2. 1000 tasks, task i returns i*i
   futures with the wrong value: 0
   total: 332833500 (expected 332833500)  OK
```

The exit code is 0 only if both checks pass, so CTest runs it too.
About 3x faster with 4 threads here. Not 4x: summing is memory-bound
(the threads mostly wait for RAM, not for the CPU), and there's the
cost of queuing and collecting 16 tasks. Times vary between runs.

## Day 5 — Correct shutdown

```cpp
void shutdown() {
    std::lock_guard<std::mutex> lock(shutdown_mutex_);
    tasks_.close();                    // 1. no new tasks; wake every sleeping worker
    for (std::thread& worker : workers_) {
        if (worker.joinable()) {
            worker.join();             // 2. wait until each one has drained the queue and exited
        }
    }
}

~ThreadPool() { shutdown(); }
```

### What it guarantees

| Situation | Result |
| --- | --- |
| Tasks still queued | They all run before `shutdown()` returns; their futures get values |
| A task still running | `shutdown()` waits for it |
| `submit()` after `shutdown()` | Throws `std::runtime_error`; nothing is queued |
| `submit()` racing with `shutdown()` | Either it throws, or its task runs. Never a broken future |
| `shutdown()` twice | The second call finds nothing to join and returns |
| `shutdown()` from two threads | The mutex makes the second wait for the first. Without it, both could `join()` the same thread: undefined behavior |
| Destructor | Calls `shutdown()`. A pool never leaves threads running, or joinable `std::thread`s (`std::terminate`) |

### Order matters

- **`close()` before `join()`.** A worker only exits when `pop()`
  returns `nullopt`, and that needs the queue closed. Joining first
  waits forever.
- **The queue is declared before `workers_`.** Members are destroyed in
  reverse order of declaration, so the queue outlives the threads. The
  destructor already joined them, but the order would also protect a
  future refactor.
- **Drain, don't discard.** It's the same choice as Week 2's `close()`:
  a successful `submit` means "this will run". A "stop now" variant
  would have to deal with every pending future (`broken_promise`).

### Pitfalls the pool doesn't solve

- **Don't call `shutdown()` (or destroy the pool) from one of its own
  tasks.** The worker running it would try to `join()` itself
  (`std::system_error`, `resource_deadlock_would_occur`).
- **Don't `get()` a future of the same pool from inside a task, unless
  you're sure a worker is free.** With 1 worker, a task that submits
  another and waits for it blocks forever: the only worker is busy
  waiting. With N workers, N such tasks at once do the same. Submitting
  from a task is fine; waiting on the result there is the problem
  (`tasks_can_submit_more_tasks` tests the safe half).
- **A task that never returns blocks `shutdown()` forever.** The pool
  can't interrupt a running task. Cancellation would need the task's
  cooperation (a flag it checks).

```bash
./build/mes3/semana3-threadpool/dia1-5/pool_demo_dia5_shutdown
```

One run:

```
1. 1 worker, 20 tasks of 5 ms queued, then shutdown()
   done when shutdown() was called: 0, after it returned: 20; every future has its value: true  OK

2. submit() after shutdown()
   threw: "ThreadPool::submit: the pool is shut down"  OK

3. pool destroyed while a 100 ms task is running
   task finished before the scope ended: true (111 ms)  OK

4. shutdown() twice, and from 2 threads at once
   tasks run: 100 of 100, no crash, no hang  OK

5. idle pool of 8: shutdown()
   joined 8 workers in 146 us  OK

all scenarios OK
```

### Tests

```bash
cmake -S . -B build
cmake --build build -j
ctest --test-dir build -L mes3-semana3 --output-on-failure
```

| Test | What it checks |
| --- | --- |
| `pool_submit` | `size()`, 0 → default count, value, arguments, `void`, `std::ref`, copies by default, move-only argument and result, member function, `mutable` lambda, exception through the future, pool still works after a task throws, 1000 futures each with its own value; non-copyable/non-movable/`explicit` and the future's type (`static_assert`) |
| `pool_concurrencia` | 4 tasks that only finish if 4 run **at once**; 20000 tasks each run exactly once; 4 client threads submitting at the same time; chunked sum of 1..10⁶; a task that submits more tasks |
| `pool_shutdown` | Queued tasks run before `shutdown()` returns (1 worker held by a gate); `submit` after shutdown throws; `submit` racing with `shutdown` (runs or throws, 50 rounds); destructor waits; `shutdown` twice; concurrent `shutdown` (50 rounds); idle pool of 8; 200 short-lived pools |
| `pool_demo_workers` | Day 2 demo: no more distinct workers than the pool size |
| `pool_demo_sums` | Day 4 demo, both checks |
| `pool_demo_shutdown` | Day 5 demo, 5 scenarios |

Each has a 60 s `TIMEOUT`: a worker that's never woken or joined hangs a
test, and the timeout turns that into a failure.

### How we know the tests are useful

Each bug was injected into a copy of the header, one at a time:

| Bug injected | Caught by |
| --- | --- |
| `shutdown()` joins without calling `close()` | All 6 (every pool's destructor hangs; TIMEOUT) |
| Destructor doesn't call `shutdown()` | All 6 (`std::terminate`: joinable `std::thread` destroyed) |
| Worker runs one task and exits (`if` instead of `while`) | All 6 |
| Constructor starts one thread fewer | `pool_submit` (`size()`), `pool_concurrencia` (4 at once), `pool_shutdown`, `pool_demo_shutdown` |
| Workers stop at `close()` without draining the queue | `pool_concurrencia`, `pool_shutdown`, `pool_demo_workers`, `pool_demo_shutdown` |
| `shutdown()` without its mutex | `pool_shutdown` (concurrent `shutdown`), `pool_demo_shutdown` |
| `submit()` ignores a refused push (no exception) | `pool_shutdown`, `pool_demo_shutdown` |

### ThreadSanitizer

```bash
cmake -S . -B build-tsan -DENABLE_TSAN=ON
cmake --build build-tsan -j
ctest --test-dir build-tsan -L mes3-semana3 --output-on-failure
```

All 6 tests and the 4 demos run under TSan with no warnings.

### Reusing Week 2's queue

The pool doesn't copy `ThreadSafeQueue.hpp`. It links Week 2's CMake
target:

```cmake
add_library(threadpool_lib INTERFACE)
target_include_directories(threadpool_lib INTERFACE include)
target_link_libraries(threadpool_lib INTERFACE tsqueue_lib)   # Week 2: include path + Threads::Threads
```

That's the Month 2 idea (targets carry their usage requirements) applied
across weeks. A fix in the queue reaches the pool on the next build. The
cost: this week can't be built on its own without Week 2's folder.
`check.hpp` is still copied, because it's a test helper, not the thing
being reused.

The demo executables are named `pool_demo_*`, not `demo_*`: CMake target
names are global to the whole build, and Week 2 already has a
`demo_dia5_shutdown`.

### Checkpoint

From the repo root:

```bash
git add CMakeLists.txt README.md mes3/semana3-threadpool/
git commit -m "Month 3 Week 3: thread pool skeleton"
```
