<!-- Windows port. Derived from intel/intel-performance-skills (MIT). Original (C) 2026 Intel Corporation. -->
# Pattern triggers: profiling output (Windows)

Use this file when you have profiling data from **Intel VTune**, **AMD uProf**,
**ETW/WPA**, flamegraphs, or any sampled CPU profile on Windows. Find the matching
pattern below, then read the linked file in `patterns/` for the full diagnosis
and fix. The `perf`→VTune/uProf/ETW signal mapping is in `PORTING-NOTES.md` §5.

A note on tools per signal type:
- **Per-instruction / per-line cycle attribution** → VTune source/assembly view,
  or AMD uProf source attribution (IBS). ETW does not provide this.
- **Aggregate counters** (IPC, cache-miss, branch-miss) → VTune
  `uarch-exploration` / `performance-snapshot`, Intel `pcm.exe`, or AMD uProf
  `tbp`/PMU.
- **Cache-line contention / HITM** → VTune **Memory Access** ("Contested
  Accesses"), or AMD uProf cache analysis (IBS).
- **Hotspot symbols / call stacks** → any of VTune hotspots, uProf assess, or
  ETW/WPA "CPU Usage (Sampled)".

---

## Quick-match table

| Signal in profile | Pattern | Detail file |
|-------------------|---------|-------------|
| Accumulate instruction (`vaddss`, `vaddpd`, `vfmadd*`) dominates the source/asm view; IPC ≪ 1; cache misses low | Serial accumulator | `patterns/parallel-accumulator.md` |
| `OTHER_ASSISTS.AVX_TO_SSE` event > 0 (Intel VTune raw event); or first SSE instruction after an AVX function carries extreme cycle count in the asm view | Missing vzeroupper | `patterns/missing-vzeroupper.md` |
| Scalar preamble (pointer subtraction + conditional branch) before an otherwise vectorizable loop; or two loop versions (one vectorized, one scalar) in the asm view for a simple array function | Missing restrict | `patterns/missing-restrict.md` |
| Scalar FP (`addsd`, `mulss`, `movsd`) or `xmm` registers in hot loop on an AVX2/AVX-512 CPU | Narrow SIMD | `patterns/simd-upconversion.md` |
| `lock cmpxchg` cluster with high density in the asm view; throughput drops with more threads | Test-and-Set spinlock | `patterns/ttas.md` |
| VTune Memory Access / uProf shows HITM (Contested Accesses) > 5% on a line; different byte offsets written by different threads | False sharing | `patterns/false-sharing.md` |
| `lock add` / `lock xadd` / `lock inc` in hot path; contested access (true sharing) on a stats/counter field | Shared statistics counter | `patterns/per-cpu-stats.md` |
| Hot symbol's module column shows a system `.dll` (not the application binary); symbol appears in `references/library-versions.md` | Library version upgrade | `patterns/library-version-upgrade.md` |
| `crc32`/`pclmulqdq`/`vpclmulqdq` instructions dominate a hot function; or a function named `crc32c`/`crc32_c`/`compute_crc32c` is prominent; single-accumulator CRC32 loop | Fast CRC32C | `patterns/fast-crc32c.md` |
| Wait/wake symbols (`RtlWakeAllConditionVariable`, `WakeByAddressAll`, `NtReleaseKeyedEvent`, scheduler dispatch) hot; context-switch rate scales with thread count; IPC collapse with high CPU utilization | CV thundering herd | `patterns/cv-thundering-herd.md` |
| Lock-wait symbols (`RtlAcquireSRWLockExclusive`, `NtWaitForAlertByThreadId`, `EnterCriticalSection` slow path, keyed-event waits) prominent; critical section is read-heavy (lookup/search); IPC drops with core count | Mutex to rwlock (SRWLOCK) | `patterns/mutex-to-rwlock.md` |
| Hot function name matches a known algorithm (`hamming_distance`, `cosine_similarity`, `jaccard_distance`, …) | Known algorithm — optimized SIMD replacement available | `references/known-algorithms-impl.md` |
| `std::sort` / `std::__introsort_loop` / comparator thunks hot in profile; data type is `float`, `double`, `int32_t`, `uint32_t`, `int64_t`, or `uint64_t` | SIMD sort | `patterns/simd-sort.md` |

---

## Pattern descriptions

### Missing restrict

The source/assembly view shows a scalar **aliasing preamble** before the main
loop: a pointer subtraction, comparison, and conditional branch to a scalar
fallback, even though the loop body is a simple array operation. Two versions of
the same loop may appear — one vectorized, one scalar — where the scalar path
exists only to handle the (never-occurring in practice) aliased case. The hot
loop may also be fully scalar if the compiler abandoned vectorization rather than
emitting the versioned form.

Read `patterns/missing-restrict.md`.

---

### Missing vzeroupper

**Intel only:** collect the raw event `OTHER_ASSISTS.AVX_TO_SSE` via
`vtune -collect-with runsa -knob event-config=OTHER_ASSISTS.AVX_TO_SSE ...`. A
non-zero count confirms the penalty. In the VTune asm view, the symptom is an
extreme cycle count on the **first SSE instruction** following a function that
uses `ymm` or `zmm0`–`zmm15` registers — the hardware is paying a transition
penalty there.

**AMD:** Zen has no AVX↔SSE transition penalty, so there is no equivalent event
and this will not appear as a hotspot on AMD. The fix (a single `vzeroupper` /
`_mm256_zeroupper()` before any exit that returns to SSE code) is still correct
for portable binaries.

Read `patterns/missing-vzeroupper.md`.

---

### Serial accumulator

The accumulate instruction (e.g., `vaddss`, `vaddpd`, `vmulss`, `vfmadd213ps`)
appears at the top of the cycle-count column for a tight loop. IPC is well below
1.0, yet cache-miss rates are low — the CPU is not waiting for memory, it is
waiting for the previous iteration's result. Cycles-per-iteration is at or above
the FP latency of the operation (typically 4–5 cycles for `vadd`/`vfma`), even
though the loop body is short.

Read `patterns/parallel-accumulator.md`.

---

### Narrow SIMD

The asm view shows scalar floating-point instructions (`addsd`, `mulss`, `movsd`,
`vaddss`, `vmulss`) or 128-bit packed operations (`xmm` register names) in the
hot loop body, on a CPU that supports AVX2 (`ymm`) or AVX-512 (`zmm`). The CPU can
process 4–8× more data per instruction than it currently does. Also applies when
aggregate counters show low IPC on a workload that is clearly CPU-bound (low cache
misses) — auto-vectorization may have produced narrow or scalar code. Confirm the
target's vector-width tier per `PORTING-NOTES.md` §2 (it varies across Intel
hybrid parts and AMD generations).

Read `patterns/simd-upconversion.md`.

---

### Test-and-Set spinlock

The asm view shows a tight cluster of `lock cmpxchg` (or `lock xchg`,
`lock cmpxchg8b`) instructions with high sample density, with no ordinary load of
the lock variable preceding the atomic. Hotspots show `spin_lock`, `cmpxchg`,
`try_lock`, or CAS wrapper functions prominently. The defining scaling signal:
throughput **declines** (not just plateaus) as thread count increases, or a
dual-profile comparison shows these functions jumping from invisible at 1 core to
dominant at N cores.

Read `patterns/ttas.md`.

---

### False sharing

VTune Memory Access (or AMD uProf cache analysis) reports HITM / Contested
Accesses above 5% on a cache line. The per-line access map shows **different byte
offsets** being written by different CPU or thread IDs — the key sign that threads
are not actually sharing data, just sharing a cache line. The hotspot function
appears in the multi-core profile but not (or barely) at 1 core, and the
regression scales linearly with thread count.

Read `patterns/false-sharing.md`.

---

### Shared statistics counter

The asm view shows `lock add`, `lock xadd`, or `lock inc` in the hot path, with
no `cmpxchg` retry loop (which would indicate the TTAS pattern instead). Memory
Access analysis shows true sharing on a counter or statistics field — the **same
byte offset** written by many CPUs. The function barely appears at 1 core but
grows linearly with thread count in the scaling profile, and field names suggest
accounting (`count`, `total`, `hits`, `misses`, `bytes`, `errors`, `stat`).

Read `patterns/per-cpu-stats.md`.

---

### Fast CRC32C

Hotspots / asm view show `crc32` (the SSE4.2 `crc32` instruction) or a
`pclmulqdq`/`vpclmulqdq` chain with only one or two vector accumulators
dominating a hot function. A single-accumulator CRC32C loop is latency-bound at
roughly 2.5 GB/s per GHz regardless of CPU clock speed or memory bandwidth — the
bottleneck is instruction-level serialization, not data throughput. The function
name itself (`crc32c`, `crc32_c`, `compute_crc32c`) is sufficient trigger even
without inspecting the loop body.

Read `patterns/fast-crc32c.md`.

---

### SIMD sort

Hotspots show `std::sort`, `std::__introsort_loop`, `std::__sort`, comparator
thunks, or a hand-rolled quicksort among the hottest symbols, and the sorted data
type is a numeric primitive (`float`, `double`, `int32_t`, `uint32_t`, `int64_t`,
`uint64_t`). Counters may also show elevated `branch-misses` — the
comparator-driven branches of introsort are notoriously hard for the branch
predictor. The bottleneck is comparison and partitioning overhead, not memory
bandwidth; replacing with x86-simd-sort gives 3–8× speedup by vectorizing both
steps with AVX-512/AVX2.

Read `patterns/simd-sort.md`.

---

### Known algorithm — optimized SIMD replacement available

Hotspots show a function whose name matches a well-known algorithm in the table
below. These algorithms have established vectorized implementations that the
agent can generate directly. Identify the ISA levels supported by the target CPU
(runtime CPUID per `PORTING-NOTES.md` §2), then read the algorithm's entry for the
dispatch strategy and implementation notes.

| Algorithm | Common function names in code |
|-----------|-------------------------------|
| Cosine Similarity | `cosine_similarity`, `cosine_sim`, `cos_sim`, `cosine_distance`, `angular_similarity`, `dot_normalized` |
| Hamming Distance | `hamming_distance`, `hamming_dist`, `hamming`, `count_differing_bits`, `bit_diff_count`, `popcount_xor` |
| Jaccard Distance | `jaccard_distance`, `jaccard_similarity`, `jaccard_sim`, `jaccard_index`, `jaccard_coeff`, `iou` |

If a function name from the table is present in the profile, read
`references/known-algorithms-impl.md` for the ISA levels, dispatch guards, and
implementation notes. Do not load it otherwise.

---

### CV thundering herd

Hotspots show wakeup machinery — `RtlWakeAllConditionVariable`,
`WakeByAddressAll`, `NtReleaseKeyedEvent`, or kernel scheduler dispatch —
consuming significant cycles, **not** lock-spin symbols. Context-switch rate
(visible in ETW/WPA "Context Switches" or VTune system overview) scales with the
number of waiting threads per broadcast. IPC collapses while CPU utilization
remains high — cores are busy with scheduler dispatch and lock re-acquisition,
not useful work. Key differentiator from lock contention: lock hold/wait times
are normal; the cost is in the wakeups themselves.

Read `patterns/cv-thundering-herd.md`.

---

### Mutex to rwlock (SRWLOCK)

Hotspots show lock-wait machinery — `RtlAcquireSRWLockExclusive`,
`EnterCriticalSection` / `RtlEnterCriticalSection` slow path,
`NtWaitForAlertByThreadId`, or keyed-event waits — with cycle count growing as
core count increases. Context-switch rate scales with thread count as threads
sleep and wake on the lock. The call chain traces to a lock protecting a lookup,
search, or status-check operation that rarely modifies data. IPC degrades with
core count even though user-space work remains constant — the incremental cycles
are pure lock serialization overhead from readers blocking each other. The fix is
a slim reader/writer lock (SRWLOCK shared mode, or `std::shared_mutex`).

Read `patterns/mutex-to-rwlock.md`.

---

### Library version upgrade

Hotspots or the asm view show a symbol whose module column names a system library
(a `.dll`) rather than the application binary. The function name matches an entry
in `references/library-versions.md` — a known hotspot for which a newer library
version ships a significantly better implementation.

The application code itself is not the bottleneck. The gain comes from the
library update, not from any source change.

Read `patterns/library-version-upgrade.md`.
