<!-- Windows port. Derived from intel/intel-performance-skills (MIT). Original (C) 2026 Intel Corporation. -->
# Windows port conventions (clang-cl, Intel + AMD)

This file is the single source of truth for the Windows port of
`performance-patterns`. Every other file in this skill follows the conventions
below. When a pattern file says "build with the project toolchain" or "inspect
the generated code", it means the commands defined here.

The **algorithm-level content** of each pattern (why a loop is slow, what the
fix is) is unchanged from the Linux original — x86 microarchitecture is identical
on Windows. Only the **toolchain mechanics** change: compiler driver, debug-info
format, code-inspection tools, CPU feature detection, and the vocabulary of
profiling output.

---

## 1. Target toolchain: clang-cl

The port targets **clang-cl** (the MSVC-compatible Clang driver, shipped with
LLVM and with Visual Studio's "C++ Clang tools for Windows" component). clang-cl
was chosen because it keeps almost all of the GCC/Clang language extensions the
original skill relies on — `__attribute__((target(...)))`, `__builtin_cpu_supports`,
`__restrict__`, `_mm256_zeroupper()`, GCC-style inline asm — while producing
native PE/COFF binaries and PDB debug info that VTune, uProf, and WinDbg
understand.

### Build commands

| Purpose | Linux original (gcc) | Windows (clang-cl) |
|---|---|---|
| Optimized + debug build | `gcc -O2 -g -o app src.c` | `clang-cl /O2 /Zi src.c /Fe:app.exe /link /DEBUG` |
| Max optimization | `gcc -O3` | `clang-cl /O2` (clang-cl maps `/O2` to `-O2`; pass `/clang:-O3` for `-O3`) |
| File-level ISA baseline | `-march=native` / `-mavx2` | `/arch:AVX2` or `/arch:AVX512`; for `-march=native` use `/clang:-march=native` |
| Per-function ISA | `__attribute__((target("avx2,fma")))` | **same** — clang supports it on the windows-msvc target |
| Assembly listing (Intel syntax) | `gcc -O2 -S` (AT&T) | `clang-cl /O2 /FA` → emits `src.asm` in Intel syntax |
| Vectorization remarks | `-fopt-info-vec` | `clang-cl /clang:-Rpass=loop-vectorize /clang:-Rpass-missed=loop-vectorize /clang:-Rpass-analysis=loop-vectorize` |

> clang-cl accepts native Clang flags by prefixing them with `/clang:`
> (e.g. `/clang:-march=native`). MSVC-style flags (`/O2`, `/Zi`, `/arch:AVX2`)
> are accepted directly.

### Code-inspection tools (all ship with LLVM)

| Linux original | Windows replacement | Note |
|---|---|---|
| `objdump -d` | `llvm-objdump -d --x86-asm-syntax=intel` | near drop-in; default syntax is AT&T, force Intel |
| `objdump -t` (symbol table) | `llvm-objdump -t` **or** `dumpbin /symbols` | |
| `objdump --dwarf=info` (debug-info presence) | **N/A** — Windows uses CodeView/PDB, not DWARF. See §4 | |
| `nm` | `llvm-nm` **or** `dumpbin /symbols` | |
| `addr2line` | `llvm-symbolizer` **or** `llvm-addr2line` | resolves via the matching PDB |

If a machine has only the MSVC toolchain installed, `dumpbin` (the MSVC linker's
dump mode, run from a Developer Command Prompt) covers symbol and disassembly
needs; `cl /FA` produces the assembly listing.

---

## 2. CPU feature detection (vendor-neutral: Intel **and** AMD)

CPUID is an architectural interface — **both Intel and AMD report features the
same way**, so detection code is vendor-neutral by construction. Never infer the
vector-width tier from the vendor string; always read it at runtime.

### In code — two options

**Option A (preferred, least change): `__builtin_cpu_supports`.**
clang's `__builtin_cpu_supports("avx2")` / `__builtin_cpu_init()` work on both
Intel and AMD and already account for OS enablement. Keep using it exactly as the
Linux original does.

**Option B (explicit / auditable, or for features the builtin doesn't expose):
`__cpuid` / `__cpuidex` + `_xgetbv`** from `<intrin.h>` (available in clang-cl):

```c
#include <intrin.h>
#include <stdint.h>

static int has_avx2(void) {
    int regs[4];
    __cpuidex(regs, 7, 0);                 /* leaf 7, subleaf 0 */
    int avx2 = (regs[1] >> 5) & 1;         /* EBX bit 5 = AVX2  */
    __cpuid(regs, 1);
    int osxsave = (regs[2] >> 27) & 1;     /* ECX bit 27 = OSXSAVE */
    int avx     = (regs[2] >> 28) & 1;     /* ECX bit 28 = AVX     */
    /* OS must have enabled XMM(1) + YMM(2) state via XCR0 */
    int ymm_os  = osxsave && ((_xgetbv(0) & 0x6) == 0x6);
    return avx && avx2 && ymm_os;
}
```

Key CPUID locations (identical on Intel and AMD):

| Feature | Leaf / subleaf | Register / bit |
|---|---|---|
| SSE4.2, POPCNT | 1 | ECX bit 20 / ECX bit 23 |
| FMA | 1 | ECX bit 12 |
| AVX (+ OSXSAVE) | 1 | ECX bit 28 (+ bit 27) |
| AVX2, BMI1/2 | 7/0 | EBX bit 5 / bits 3,8 |
| AVX-512 F/DQ/BW/VL | 7/0 | EBX bits 16 / 17 / 30 / 31 |

> **OS-enablement check is mandatory on Windows (`_xgetbv`).** CPUID can report
> AVX/AVX-512 support while the OS has not enabled the corresponding XSAVE state.
> Check XCR0 bits: 1 (SSE) + 2 (YMM) for AVX; additionally 5 (opmask) + 6
> (ZMM_Hi256) + 7 (Hi16_ZMM) for AVX-512. `__builtin_cpu_supports` already does
> this internally; the manual `__cpuid` path must add it.

### From the shell (for reporting / one-off checks)

`/proc/cpuinfo` has no Windows equivalent. Use whichever is available:

```powershell
# Vendor, model, core/thread counts (does NOT list ISA flags)
Get-CimInstance Win32_Processor |
  Select-Object Name, Manufacturer, NumberOfCores, NumberOfLogicalProcessors
```

For ISA flags from the shell, use **Sysinternals `coreinfo64 -f`** (lists AVX,
AVX2, AVX-512 sub-features, FMA, etc.; vendor-neutral) or a small CPUID helper
compiled from Option B above. Logical-CPU count (`nproc` equivalent):
`$env:NUMBER_OF_PROCESSORS` or the `NumberOfLogicalProcessors` field above.

### Vector-width tier (drives SIMD-width recommendations)

| Tier | Condition (runtime CPUID) | Max packed register |
|---|---|---|
| AVX-512 | `avx512f` present **and** OS-enabled | ZMM (512-bit) |
| AVX2 | `avx2` present, no avx512f | YMM (256-bit) |
| AVX | `avx` present, no avx2 | YMM (256-bit, packed FP only) |
| SSE | none of the above | XMM (128-bit) |

Vendor nuances — **detect, never assume**:
- **AMD Zen 4 / Zen 5** support AVX-512 (architecturally; Zen 4 runs it on a
  256-bit datapath, so it is correct but not always 2× the AVX2 throughput).
  AMD before Zen 4 caps at AVX2.
- **Intel hybrid client parts (P + E cores)** often have AVX-512 **fused off**
  even though the P-core core supports it. Runtime CPUID + the `_xgetbv` check
  is the only reliable signal.
- Cache line is **64 bytes on both Intel and AMD x86-64** → `alignas(64)` for
  false-sharing padding is correct on both.

### Vendor branch (hand-off to the data-collection skill)

Detect the vendor from CPUID leaf 0 (vendor string `"GenuineIntel"` vs
`"AuthenticAMD"`) so the future `windows-perf` skill can pick the right profiler:
**Intel → VTune / Intel PCM**, **AMD → AMD uProf (`AMDuProfCLI`)**. The pattern
files in this skill are vendor-neutral and do not need this branch; it is recorded
here for the collection layer.

---

## 3. Runtime dispatch: no IFUNC on Windows

**The most important code-level change.** PE/COFF has **no IFUNC mechanism**, so
`__attribute__((target_clones(...)))` (Mechanism A in the Linux `cpu-dispatch.md`)
**does not work on the windows-msvc target** — clang cannot emit the IFUNC
resolver. On Windows, **always use manual function-pointer dispatch (Mechanism B)**:
distinct named variants, each guarded with `__attribute__((target(...)))`, wired
together with a one-time `__builtin_cpu_supports` dispatch into a `static` function
pointer.

The Linux verification step `objdump -t | grep .resolver` does not apply; instead
verify the dispatch pointer is initialised on first call (see
`library/cpu-dispatch.md`). Everything else about Mechanism B is unchanged.

---

## 4. Debug info: PDB instead of DWARF

clang-cl emits **CodeView** debug info (`/Zi` or `/Z7`) and the linker writes a
`.pdb` (`/link /DEBUG`). There is no DWARF and no `-g` "embedded in the binary"
notion to grep for. To check whether a binary is debuggable:

```powershell
# 1. The matching .pdb exists next to the .exe / .dll, AND
# 2. the binary carries a CodeView debug record:
dumpbin /HEADERS app.exe | Select-String "CodeView|Debug Directories"
# or, with LLVM:
llvm-pdbutil dump --summary app.pdb
```

To recompile for annotation, add `/Zi` to the **exact original command, changing
nothing else** (same `/O2`, same defines) and relink with `/DEBUG` — the
"only add debug info, never change optimization" rule from the Linux original
applies identically. After recompiling, re-run the profiler: any prior collection
references stale addresses.

Keep `_NT_SYMBOL_PATH` pointed at your PDB output directory so VTune / uProf /
WinDbg resolve symbols automatically.

---

## 5. Profiling-output vocabulary (Intel VTune / AMD uProf / ETW)

`from-profile.md` describes signals in terms of these tools instead of `perf`.
Quick mapping of the Linux signals used throughout the skill:

| Linux `perf` signal | Intel (VTune / PCM) | AMD (uProf) | ETW (WPR/WPA, vendor-neutral) |
|---|---|---|---|
| `perf stat` IPC / cache-miss / branch-miss | `vtune -collect performance-snapshot` / `-collect uarch-exploration`; `pcm.exe` | `AMDuProfCLI collect --config tbp` (+ PMU) | limited; CPU-usage by stack only |
| `perf record` + `perf report` hotspots | `vtune -collect hotspots` then `vtune -report hotspots` | `AMDuProfCLI collect --config assess` | `wpr -start CPU` → analyze in WPA |
| `perf annotate` per-line cycles | VTune source/assembly view (its strength) | uProf source attribution (IBS) | — |
| `perf c2c` HITM / false sharing | VTune **Memory Access** → "Contested Accesses" / HITM | uProf cache analysis (IBS-based) | — |
| `other_assists.avx_to_sse` (vzeroupper) | raw event via `vtune -collect-with runsa -knob event-config=OTHER_ASSISTS.AVX_TO_SSE` | **N/A** — Zen has no AVX↔SSE transition penalty | — |

> **Vendor nuance for the vzeroupper pattern:** the AVX↔SSE transition *penalty*
> is an **Intel-microarchitecture** effect. AMD Zen does not pay it, so the
> `other_assists.avx_to_sse` *profiling trigger* is Intel-only. The
> *correctness* reason to emit `vzeroupper` (clean upper-state for portable
> binaries) still holds everywhere, so the source-code guidance is unchanged.

---

## 6. Language keyword quick-reference (Windows)

| Concern | C (clang-cl) | C++ (clang-cl) |
|---|---|---|
| No-alias hint | `restrict` (C99, supported) or `__restrict` | `__restrict` (MSVC spelling; also `__restrict__`) |
| Read-only input | `const T * restrict` | `const T * __restrict` |
| SIMD upper-state cleanup | `_mm256_zeroupper()` | `_mm256_zeroupper()` |
| Force no-inline | `__attribute__((noinline))` or `__declspec(noinline)` | same |
| Cold function | `__attribute__((cold))` (clang) | `[[gnu::cold]]` (clang) |
| Cache-line padding | `alignas(64)` (`<stdalign.h>`) or `__declspec(align(64))` | `alignas(64)` |
| Per-function ISA | `__attribute__((target("avx2")))` | same |
| Runtime dispatch | `__builtin_cpu_supports` + manual pointer (**no** `target_clones`) | same |

`__restrict` is preferred in shared headers because it is spelled the same by
clang-cl **and** MSVC, maximising portability if part of the codebase is later
built with `cl.exe`.
