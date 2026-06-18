<!-- Windows port. Derived from intel/intel-performance-skills (MIT). Original (C) 2026 Intel Corporation. -->
# Pattern: condition variable thundering herd

## When to apply

Apply when a condition variable (`WakeAllConditionVariable` / `notify_all`, or a
`notify_one` loop) wakes far more threads than can make progress. At high core
count (HCC) scale,
the wasted wakeups dominate runtime: woken threads race for the mutex, find no
work (or the predicate already consumed), and immediately re-block.

### Source code signals

- `WakeAllConditionVariable(&cv)` or `cv.notify_all()` used to wake a worker pool
  where only a subset of waiters have work available
- `WakeConditionVariable()` or `notify_one()` called in a loop to wake N threads
  sequentially (O(N) wake calls)
- A dispatcher/leader that wakes all threads unconditionally, regardless of how
  many jobs are pending: `for (i = 0; i < nthreads; i++) wake(thread[i])`
- Thread pool workers that call `SwitchToThread()` or immediately re-block after
  wakeup — a sign they were woken unnecessarily

### Profiling signals

- `RtlWakeAllConditionVariable`, `RtlWakeConditionVariable`,
  `WakeByAddressAll`, `WakeByAddressSingle`, scheduler dispatch, or
  `NtWaitForAlertByThreadId` wait paths are prominent in VTune / uProf / WPA
- `WakeAllConditionVariable` / `WakeConditionVariable` hot in flamegraph
- Context-switch rate anomaly: VTune / uProf / WPA shows context switches per second
  scaling with N waiters per broadcast, far exceeding the natural work rate
- IPC collapse combined with high CPU utilization — cores are busy doing
  scheduler work (wakeup dispatch, mutex re-acquisition), not useful computation
- `SwitchToThread`, `Sleep(0)`, or wait re-entry is prominent when threads find
  no work after waking
- ETW/WPA wait analysis or profiler wait stacks show high-frequency
  `WakeAllConditionVariable` / `WakeByAddressAll` calls (thundering herd) or
  rapid bursts of single-wake calls (notify_one loop)
- `ETW scheduler latency analysis` shows high `max_lat` — woken threads cannot run
  immediately because all CPUs are occupied by the N-1 other woken threads

### Distinguishing from lock contention

CV scaling problems are **invisible to lock profiling tools** (`Windows lock/wait analysis`
shows normal hold/wait times). The key differentiator:

| Symptom | Lock contention | CV thundering herd |
|---------|----------------|-------------------|
| VTune/uProf/WPA hot symbol | lock acquire / wait path | wake-all / scheduler dispatch path |
| Lock wait time | High | Normal |
| Context-switch rate | Moderate | Very high |
| Wake-call frequency | Low | High |

---

## Why this is slow

When `notify_all()` fires with N waiters:

```
Thundering Herd: notify_all with N waiters

  t0: notify_all() → N threads become runnable simultaneously
  t1: All N race for mutex re-acquisition (mandatory by CV semantics)
      → only 1 wins, N-1 immediately block on the mutex
  t2: Each of the N-1 losers pays a full wait/wake round-trip
      (wake → schedule → attempt acquire → fail → sleep)
  t3: Threads wake one-by-one as holder releases mutex
      Most re-check predicate, find nothing, go back to sleep
```

The cost per `notify_all` call:
- O(N) context switches
- O(N) wait/wake transitions
- O(N) scheduler IPI dispatches (cross-core interrupts)
- Burst of RFO traffic on the mutex cache line as N cores attempt acquire

With a sequential `WakeConditionVariable` / `notify_one` loop, each call can
become a separate wake + scheduler dispatch + context switch. At 160 threads:
`T_wakeup ≈ N × 5µs ≈ 800µs` of pure wakeup overhead per dispatch round. Treat
the 5us value as a sizing heuristic; measure on the target Windows machine
before making a numerical claim.

**Why this worsens super-linearly with core count.** If T threads wake for J
jobs (J << T):

```
Wasted wakeups per round   = T - J   (grows with T)
Failed mutex acquisitions  ≈ T - J   (grows with T)
yield()/re-block calls     ≈ T - J   (grows with T)
```

On a 64-core system with 40 jobs, 24 threads waste — modest. On 160 cores,
120 threads waste — 75% of all wakeup effort is pure overhead.

---

## The fix

Choose the strategy that matches the wakeup topology:

### Fix 1: Precise wakeup count (dispatcher → workers)

When a dispatcher knows how many jobs are available, wake exactly that many
threads:

```cpp
// Before: wake all threads regardless of available work
for (int i = 0; i < num_threads; i++)
    cv.notify_one();

// After: wake only as many as there are jobs, with early exit
int threads_to_wake = std::min(num_threads, num_jobs);
for (int i = 0; i < threads_to_wake; i++) {
    if (all_jobs_claimed()) break;  // early termination
    cv.notify_one();
}
```

This eliminates wasted wakeups entirely. Combined with early termination
(checking whether all jobs have been claimed during the wakeup loop), it
handles the case where early-woken threads consume multiple jobs.

### Fix 2: Tree wakeup (leader → N followers)

When a leader must wake all N followers (all have work to do), replace the
O(N) sequential loop with an O(sqrt(N)) or O(log N) tree:

```
// Sequential: Leader wakes N writers one by one
Leader → W1 → W2 → W3 → ... → WN     (O(N) elapsed time)

// Tree (K=3): Leader wakes K helpers, then all wake in parallel
Step 1: Leader → W1, W2, W3            (O(K) elapsed time)
Step 2: Leader  → W4, W8, W12
        W1      → W5, W9, W13          (O(N/K) elapsed time)
        W2      → W6, W10, W14
        W3      → W7, W11, W15

Total elapsed: O(K + N/(K+1)) ≈ O(sqrt(N))  when K = sqrt(N)
```

Implementation sketch:

```cpp
void tree_wakeup(int total, int branch_factor) {
    int helpers = std::min(branch_factor, total);
    // Phase 1: wake helpers
    for (int i = 0; i < helpers; i++)
        wake(thread[i]);  // these threads know to help wake others

    // Phase 2: leader + helpers wake remaining threads in parallel
    int my_start = helpers;
    int stride = helpers + 1;
    for (int i = my_start; i < total; i += stride)
        wake(thread[i]);
}

// Each helper runs a similar loop for its assigned range
```

### Fix 3: Replace `notify_all` with `notify_one` + hand-off

When only one thread can make progress at a time (single-consumer pattern),
wake exactly one. That thread, after finishing, wakes the next:

```cpp
// Producer: wake exactly one consumer
{
    std::lock_guard lock(mtx);
    queue.push(item);
}
cv.notify_one();  // notify after releasing mutex to avoid waking into contention

// Consumer: after processing, pass the baton if work remains
{
    std::unique_lock lock(mtx);
    cv.wait(lock, [&]{ return !queue.empty(); });
    auto item = queue.pop();
    bool more = !queue.empty();
    lock.unlock();
    if (more)
        cv.notify_one();  // wake next consumer after releasing mutex
    process(item);
}
```

### Fix 4: Replace CV with semaphore (counter-based predicates)

When the condition is simply "N units are available", a semaphore avoids the
mutex re-acquisition race entirely:

```cpp
// Before: CONDITION_VARIABLE + SRWLOCK + counter
AcquireSRWLockExclusive(&lock);
while (count == 0)
    SleepConditionVariableSRW(&cv, &lock, INFINITE, 0);
count--;
ReleaseSRWLockExclusive(&lock);

// After: semaphore (no mutex re-acquisition per wakeup)
WaitForSingleObject(sem, INFINITE);  // blocks only if count == 0
```

Windows semaphores (`CreateSemaphore`, `ReleaseSemaphore`,
`WaitForSingleObject`) avoid the mutex re-acquisition storm when the predicate is
just "N units are available." Portable C++ code can use
`std::counting_semaphore`.

### When NOT to apply

- **All waiters genuinely need to wake** (barrier synchronization where all N
  threads must proceed) — use `std::barrier` or `std::latch` instead of manual
  CV, as they implement wakeup more efficiently
- **The predicate check is the expensive part** — if re-checking the predicate
  (not the wakeup machinery) is the bottleneck, the thundering herd pattern
  does not apply

---

## Verification

After applying the fix:

1. **Correctness** — verify no lost wakeups: every job is eventually processed;
   no thread sleeps forever. Run stress tests with varying job counts and
   thread counts.
2. **Wait/wake trace** — ETW/WPA wait analysis or profiler wait stacks should
   show reduced wake frequency and fewer wake-all calls.
3. **Context switches** — VTune / uProf / WPA should show a
   proportional reduction (from O(N) per dispatch to O(J) where J = job count).
4. **IPC recovery** — IPC should improve as cores spend time on useful work
   instead of scheduler thrash.
5. **Scaling test** — throughput at high core counts should improve; the symptom
   "performance gets worse past N cores" should disappear or shift to a higher
   core count.

---

## Presenting this to the user

1. Show the profiler evidence: wake-all symbols, scheduler dispatch cost,
   context-switch rate, or `SwitchToThread` / wait re-entry dominance.
2. Identify the `notify_all` or `notify_one` loop in source code and state the
   ratio: "N threads woken for J jobs means N-J wasted wakeups per round."
3. Explain in one paragraph: "Each wasted wakeup costs a wake + scheduler dispatch +
   context switch + mutex re-acquisition attempt. At 160 cores with 40 jobs,
   that's 120 × ~5µs = 600µs of pure overhead per dispatch — often exceeding
   the actual work time."
4. Present the appropriate fix (precise wakeup, tree wakeup, hand-off, or
   semaphore) based on the wakeup topology.
5. Note expected improvement: 49–84% for precise wakeup (OpenCV case), 3× for
   tree wakeup (RocksDB case), depending on the ratio of wasted wakeups to
   useful work.
