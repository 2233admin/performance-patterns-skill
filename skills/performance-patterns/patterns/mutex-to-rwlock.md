<!-- Windows port. Derived from intel/intel-performance-skills (MIT). Original (C) 2026 Intel Corporation. -->
# Pattern: mutex protecting read-heavy operations -> SRWLOCK

## When to apply

Apply when an exclusive lock (`CRITICAL_SECTION`, exclusive `SRWLOCK`, or
`std::mutex`) protects a critical section where the majority of acquisitions
perform only reads. Under contention at high core counts, all readers serialize
on the exclusive lock even though they do not conflict with each other.

### Source code signals

- `EnterCriticalSection`, `AcquireSRWLockExclusive`, or `std::mutex::lock`
  guarding a lookup, search, status check, or cache read
- The common path only reads protected state, while insertion, creation, or
  update happens on a rare branch
- Read-to-write ratio exceeds roughly 75% (writes below about 25% of
  acquisitions)
- The protected data structure is long-lived and accessed by many threads
  (unit table, connection pool, routing table, config cache)

### Profiling signals

- `RtlEnterCriticalSection`, `RtlAcquireSRWLockExclusive`,
  `RtlpWaitOnCriticalSection`, `NtWaitForAlertByThreadId`, or keyed-event wait
  paths are prominent in VTune / uProf / WPA wait stacks
- IPC drops as core count grows while user-space work remains constant
- Kernel or scheduler wait time increases with core count because user-space
  locks fall into their blocking paths
- Lock/wait analysis shows high contention or wait time relative to hold time
  for the identified lock

Kernel-mode note: the Linux upstream discusses kernel `mutex` -> `rwlock_t` /
`rw_semaphore`. In Windows kernel code the analogous reader/writer primitives are
`ERESOURCE` and push locks (`EX_PUSH_LOCK`); this skill otherwise focuses on
user-space Windows.

---

## Why this is slow

A mutex or exclusive `SRWLOCK` is an **exclusive lock**: every acquisition moves
the lock cache line to Modified state via an atomic read-for-ownership operation.
Even two threads that only read the protected data must take turns:

```text
Exclusive lock with N readers:

  Thread 1: [exclusive acquire] read data [release]
  Thread 2:  <- waits ----------> [exclusive acquire] read data [release]
  Thread 3:  <- waits ------------------------------> [exclusive acquire] ...
  ...
```

At high core counts this creates:

1. **O(N) wait time per reader**: each reader waits for previous readers even
   though no data is being modified.
2. **Cache-line bouncing**: the lock word repeatedly transfers ownership between
   cores.
3. **Scheduler cost**: once the lock falls out of its fast path, blocked waiters
   add context switches and wakeups to every handoff.

---

## The fix: replace exclusive locking with shared/exclusive SRWLOCK

An `SRWLOCK` distinguishes shared read acquisitions from exclusive write
acquisitions:

- **Readers** use `AcquireSRWLockShared` / `ReleaseSRWLockShared`, so multiple
  readers can proceed simultaneously.
- **Writers** use `AcquireSRWLockExclusive` / `ReleaseSRWLockExclusive`, keeping
  the same exclusion as the original mutex for mutations.

Reader-count bookkeeping still produces some coherence traffic, so scaling is
not perfectly linear at very high core counts. It is still far less costly than
exclusive handoff between all readers.

### User-space Windows

```c
#include <windows.h>

static SRWLOCK table_lock = SRWLOCK_INIT;

/* Before: exclusive lock for a read-only lookup */
static CRITICAL_SECTION table_cs;

void lookup_before(int key) {
    EnterCriticalSection(&table_cs);
    result = search(table, key);
    LeaveCriticalSection(&table_cs);
}

/* After: shared lock for readers */
void lookup_after(int key) {
    AcquireSRWLockShared(&table_lock);
    result = search(table, key);
    ReleaseSRWLockShared(&table_lock);
}

void insert_after(int key, void *value) {
    AcquireSRWLockExclusive(&table_lock);
    add(table, key, value);
    ReleaseSRWLockExclusive(&table_lock);
}
```

Portable C++ code can use `std::shared_mutex` with
`std::shared_lock<std::shared_mutex>` for readers and `std::unique_lock` for
writers.

### Double-check on the write path

When the read path discovers a write is needed (for example, a cache miss
requiring insertion), double-check after acquiring the write lock:

```c
AcquireSRWLockShared(&table_lock);
unit = search(table, key);
ReleaseSRWLockShared(&table_lock);

if (!unit) {
    AcquireSRWLockExclusive(&table_lock);
    unit = search(table, key);  /* another thread may have inserted it */
    if (!unit) {
        unit = create_and_insert(table, key);
    }
    ReleaseSRWLockExclusive(&table_lock);
}
```

The window between releasing the shared lock and acquiring the exclusive lock
allows another thread to perform the same insertion. Without the double-check,
duplicate entries or corruption can result.

### When NOT to apply

- **Write-heavy workloads** (>50% writes): reader/writer lock bookkeeping and
  writer invalidation may cost more than a plain exclusive lock.
- **Very short critical sections** (a few instructions): lock bookkeeping can
  dominate the protected work.
- **Writer latency is critical**: reader/writer locks can delay writers under
  continuous read traffic. Measure the target implementation and workload.
- **Upgrade-in-place is required**: Win32 `SRWLOCK` has no safe read-to-write
  upgrade operation. Release the shared lock, acquire exclusive, and double-check.

---

## Verification

After applying the fix:

1. **Correctness**: run the existing tests and stress tests. Pay special
   attention to the double-check on the write path.
2. **Profiling**: rerun VTune / uProf / WPA and confirm exclusive-lock wait
   stacks (`RtlEnterCriticalSection`, `RtlAcquireSRWLockExclusive`,
   keyed-event waits) drop or move to the true write path.
3. **IPC recovery**: VTune performance snapshot, Intel PCM, or uProf PMU data
   should show IPC recovering as core count grows.
4. **Scaling test**: measure throughput at multiple core counts; the curve
   should scale with readers rather than flattening or declining.

A reproducible micro-benchmark is available in `patterns/tests/`
(`mutex-to-rwlock-bench.c` and `run-mutex-to-rwlock-bench.ps1`). Any collected
numbers must be labeled with the OS and machine where they were measured.

---

## Presenting this to the user

1. Show the profiler evidence with the lock/wait symbol and its cycle or wait
   percentage.
2. Identify the lock from the call chain and show the protected critical section.
3. Annotate which operations are reads vs. writes, and state the estimated
   read/write ratio.
4. Explain in one paragraph: "A mutex serializes all readers even though they
   do not conflict. With N cores, each reader waits for N-1 predecessors. A
   shared `SRWLOCK` lets readers proceed together while keeping writes exclusive.
   Some coherence traffic remains for reader-count updates, but it is much less
   costly than exclusive handoff between readers."
5. Present the before/after code with separated read and write paths.
6. Set expectations from measurement, not from the port: improvements depend on
   read/write ratio, critical-section length, and core count.
