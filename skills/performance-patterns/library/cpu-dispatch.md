<!-- Windows port. Derived from intel/intel-performance-skills (MIT). Original (C) 2026 Intel Corporation. -->
# Library: runtime CPU dispatch (Windows)

A reusable implementation guide for selecting the fastest available variant of a
function at runtime, based on what the CPU supports. This technique applies
whenever a pattern fix produces multiple performance-level implementations of the
same function.

**Used by:** `patterns/simd-upconversion.md`, `patterns/parallel-accumulator.md`,
and any future pattern that generates multiple CPU-specific variants.

> **Read `PORTING-NOTES.md` first.** This file assumes the clang-cl toolchain and
> the vendor-neutral CPUID conventions defined there.

---

## The Windows decision: there is only one mechanism

On Linux/ELF the upstream skill offers two mechanisms: `target_clones`
(compiler-driven, via an IFUNC resolver) and `__builtin_cpu_supports` (manual
function-pointer dispatch).

**On Windows there is no IFUNC.** PE/COFF has no mechanism for a load-time
resolver to rewrite a symbol, so `__attribute__((target_clones(...)))` **cannot
be lowered on the `x86_64-pc-windows-msvc` target** — clang will reject it or
fail to emit the resolver. Therefore:

> **Always use manual function-pointer dispatch (Mechanism B).** Write distinct
> named variants, guard each with `__attribute__((target(...)))`, and wire them
> with `__builtin_cpu_supports` into a one-time-initialised `static` function
> pointer.

This is also exactly what the upstream skill recommends "when in doubt" — it is
explicit, auditable, and works for every variant including hand-written
intrinsics and inline asm. The Windows port simply makes it mandatory.

If you encounter existing code that already uses `target_clones` (ported from
Linux), convert it to the manual pattern below.

---

## Manual dispatch (the only mechanism on Windows)

The dispatch function runs once on the first call, stores the result in a
`static` function pointer, and every subsequent call is just an indirect branch —
essentially zero overhead on any modern branch predictor.

### Core pattern

```c
#include <intrin.h>     /* clang-cl: __cpuid/__cpuidex/_xgetbv if you use Option B */

typedef float (*dot_fn_t)(const float * __restrict, const float * __restrict, int);

static dot_fn_t dot_dispatch(void)
{
    __builtin_cpu_init();                                  /* required before queries */
    if (__builtin_cpu_supports("avx512f"))   return dot_avx512;
    if (__builtin_cpu_supports("avx2"))      return dot_avx2;
    if (__builtin_cpu_supports("sse4.2"))    return dot_sse42;
    return dot_c;
}

float dot(const float * __restrict a, const float * __restrict b, int n)
{
    static dot_fn_t fn = NULL;
    if (!fn)
        fn = dot_dispatch();
    return fn(a, b, n);
}
```

The `static` pointer is written once and never changes, making it safe in
multi-threaded code without a lock (worst case: two threads race on first call
and both write the same pointer value).

> **Vendor-neutral by construction.** `__builtin_cpu_supports` and CPUID report
> the same feature bits on Intel and AMD, so this dispatch needs no vendor
> branch. AMD Zen 4/5 will correctly select the `avx512f` variant; older AMD and
> Intel hybrid parts with AVX-512 fused off will fall through to `avx2`. Do not
> add a `"GenuineIntel"`/`"AuthenticAMD"` check to gate ISA selection — gate on
> the feature bit only.

### Feature-string note (clang)

clang's `__builtin_cpu_supports` accepts both subarchitecture levels and
fine-grained feature strings:

| Argument | Guarantees |
|----------|-----------|
| `"sse4.2"` | SSE4.2 (+ SSE/SSE2/SSE3/SSSE3/SSE4.1, POPCNT) |
| `"avx2"` | AVX, AVX2, FMA-capable Haswell+ baseline |
| `"avx512f"` | AVX-512 Foundation (Skylake-X, Ice Lake, Zen 4, and later) |

clang also accepts the `"x86-64-v2/v3/v4"` micro-architecture levels. Prefer a
single covering check over chaining several `&&` calls.

### `__attribute__((target(...)))` on each variant

Guard each variant's definition with a matching `target` attribute (clang
supports this on the windows-msvc target). This lets the compiler emit the
correct instruction encoding even when the translation unit's file-level `/arch`
baseline is lower:

```c
__attribute__((target("avx512f")))
static float dot_avx512(const float * __restrict a, const float * __restrict b, int n)
{
    /* AVX-512 intrinsics / zmm registers */
}

__attribute__((target("avx2,fma")))
static float dot_avx2(const float * __restrict a, const float * __restrict b, int n)
{
    /* AVX2 + FMA intrinsics */
}
```

The combination of `__attribute__((target))` on the definition and
`__builtin_cpu_supports` in the dispatch function is the correct pattern. Without
`target` on the definition, the compiler may not encode the instructions
correctly when the file-level `/arch` baseline is lower than what the variant
requires.

> **Alternative if you prefer not to rely on per-function `target`:** put each
> variant in its **own `.c`/`.cpp` file** compiled with the matching
> `/arch:AVX2` or `/arch:AVX512`, declare them in a shared header, and dispatch
> as above. This is the most MSVC-compatible layout and is required if any part
> of the build later uses `cl.exe` (which has no per-function target attribute).

---

## Option B: explicit `__cpuid` / `_xgetbv` detection

Use when you want auditable, dependency-free detection, or need a feature that
`__builtin_cpu_supports` does not expose. This is fully vendor-neutral. The
**OS-enablement check via `_xgetbv` is mandatory on Windows** (see
`PORTING-NOTES.md` §2):

```c
#include <intrin.h>
#include <stdint.h>

static int os_avx_enabled(void) {      /* XMM + YMM state enabled by the OS */
    return (_xgetbv(0) & 0x6) == 0x6;
}
static int os_avx512_enabled(void) {   /* + opmask + ZMM_Hi256 + Hi16_ZMM */
    return (_xgetbv(0) & 0xE6) == 0xE6;
}

static dot_fn_t dot_dispatch(void) {
    int r[4];
    __cpuid(r, 1);
    int osxsave = (r[2] >> 27) & 1;
    int avx     = (r[2] >> 28) & 1;
    __cpuidex(r, 7, 0);
    int avx2    = (r[1] >> 5)  & 1;
    int avx512f = (r[1] >> 16) & 1;

    if (avx512f && osxsave && os_avx512_enabled()) return dot_avx512;
    if (avx2    && avx && osxsave && os_avx_enabled()) return dot_avx2;
    return dot_c;
}
```

### Correctness rule: the guard must cover all required flags

The dispatch guard must fully cover (equal or be a superset of) every CPUID flag
required by the guarded code. Under-specification causes **illegal-instruction
faults** (`STATUS_ILLEGAL_INSTRUCTION`, 0xC000001D on Windows) on CPUs that pass
the guard but lack a required feature — and, separately, AVX/AVX-512 code faults
if the OS-enablement (`_xgetbv`) check is skipped even on a capable CPU.

After generating or modifying dispatch code, verify the CPUID annotations and
guard strings — any widening or rewriting operation changes the required flags.
If a `cpuid-check` skill is available, invoke it; otherwise verify manually that
each guard fully covers all instructions used in the guarded block, **including
the `_xgetbv` OS check for any AVX/AVX-512 variant**.

---

## Verifying dispatch works (Windows)

There is **no `.resolver` symbol** to look for (that is an IFUNC artifact and
does not exist on PE). Verify instead that:

1. **The variants are present and distinct** in the binary:
   ```powershell
   llvm-objdump -t app.exe | Select-String "dot_avx512|dot_avx2|dot_c"
   # or: dumpbin /symbols app.exe | findstr "dot_"
   ```
2. **The right variant runs on this CPU** — set a breakpoint on the dispatch
   function or log which pointer was selected on first call, and confirm it
   matches the CPU's tier from `PORTING-NOTES.md` §2.
3. **No illegal-instruction fault** on the lowest-tier hardware you support
   (or in an emulator constrained to AVX2 / SSE-only), which would indicate an
   under-specified guard or a missing `_xgetbv` check.

---

## Adapting to other compilers / vendors on Windows

| Environment | Adaptation |
|-------------|-----------|
| clang-cl (this port) | `__builtin_cpu_supports` + `__attribute__((target))` + manual pointer. No `target_clones`. |
| MSVC `cl.exe` | No `__builtin_cpu_supports`, no per-function `target`. Use `__cpuid`/`__cpuidex` + `_xgetbv` (Option B) and compile each variant in its own TU with `/arch:`. `IsProcessorFeaturePresent()` covers a limited flag set (e.g. `PF_AVX2_INSTRUCTIONS_AVAILABLE`). |
| AMD vs Intel | No difference in dispatch — gate on feature bits, never the vendor string. The vendor string is only used by the data-collection skill to pick VTune/PCM vs uProf. |
| Shared library (`.dll`) | Manual dispatch is preferred and works without init-ordering concerns. Initialise the pointer on first call rather than in `DllMain` (which runs under loader lock). |
