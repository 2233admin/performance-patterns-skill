<!-- Native Linux notes for performance-patterns. -->
# Native Linux CPU performance

Use this file when the target process runs on native Linux (bare metal, VM, or
container) rather than Windows. The algorithmic pattern catalog is the same x86
knowledge; the mechanics differ.

## Tooling map

| Task | Native Linux default |
|---|---|
| Quick counters | `perf stat`, `toplev`, vendor PMU tools |
| Hot CPU stacks | `perf record -g`, `perf report`, flamegraphs |
| Source/assembly attribution | `perf annotate`, `objdump -d`, `llvm-objdump` |
| False sharing / HITM | `perf c2c`, Intel VTune Memory Access on Linux |
| Compiler remarks | GCC `-fopt-info-vec`, Clang `-Rpass=loop-vectorize` |
| Debug info | DWARF from `-g`; keep optimization flags unchanged |
| CPU flags | `/proc/cpuinfo`, `lscpu`, CPUID helpers |

## Linux translation rules

- Runtime dispatch may use compiler multiversioning where the project already
  supports ELF/GCC/Clang workflows, but manual dispatch remains acceptable and
  easier to audit across platforms.
- Linux synchronization examples map to `pthread_mutex_t`, `pthread_rwlock_t`,
  futex-backed condition variables, `std::mutex`, and `std::shared_mutex`.
- For Linux kernel code, keep kernel primitives distinct from user-space
  pthread/C++ primitives.
- For containers, verify the profiler can see host PMU events; missing
  permissions can make `perf` output misleading.

## Minimum evidence

Ask for:

```bash
uname -a
lscpu
gcc --version || clang --version
perf --version
perf stat -d -- <workload>
perf record -g -- <workload>
```

If the user provides only source code, use `triggers/from-source.md`, but present
Linux verification commands rather than Windows VTune/uProf commands.
