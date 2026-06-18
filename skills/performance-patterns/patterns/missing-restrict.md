<!-- Windows port. Derived from intel/intel-performance-skills (MIT). Original (C) 2026 Intel Corporation. -->
# Pattern: missing `restrict` / `__restrict` on pointer parameters (Windows)

## When to apply

Apply to functions that take two or more pointer parameters where at least one is
written, and those pointers are guaranteed by the caller to refer to
non-overlapping memory. Without a no-alias qualifier, the compiler must assume
that a write through one pointer might alias a read through another, which forces
it to either:

- emit a **runtime alias check** (versioned loop: overlap test → scalar fallback
  or vectorized path), adding preamble code and i-cache pressure, or
- **give up on auto-vectorization entirely** for that loop.

The qualifier is a contract: you promise the compiler the pointers do not
overlap. In return it eliminates the alias check and may produce a tighter, fully
vectorized loop.

**Windows / clang-cl spelling:** use the C99 `restrict` keyword in C, and
`__restrict` in C++ (clang-cl and MSVC both accept `__restrict`; clang also
accepts `__restrict__`). Prefer `__restrict` in shared headers so the code is
valid whether compiled by clang-cl or `cl.exe`.

### Source code signals

- A function takes two or more pointer parameters, at least one is written
- The function processes independent input and output buffers:
  `void process(float *in, float *out, int n)`,
  `void add(const float *a, const float *b, float *dst, int n)`
- No `restrict` / `__restrict` qualifier on any of the pointer parameters
- The loop body reads from one pointer and writes to a different one
- Caller documentation or usage clearly shows the buffers never overlap

### Profiling signals

- The VTune / uProf source/assembly view shows a **scalar preamble** before the
  main loop body — typically a pointer subtraction, comparison, and conditional
  branch to a scalar fallback — even though the loop body is otherwise simple and
  vectorizable
- Two versions of the same loop appear in the assembly: one vectorized
  (`ymm`/`zmm` instructions), one scalar; the scalar version is the aliasing
  fallback and should be unreachable in normal use
- A hot loop is fully scalar (`addss`, `movss`, `mulss`) even though there are
  no dependencies, branches, or function calls in the loop body — the compiler
  abandoned vectorization due to aliasing uncertainty

---

## Why this is slow

The C/C++ standard allows any two pointers of compatible type to alias each other.
When the compiler sees:

```c
void add(float *a, float *b, float *dst, int n) {
    for (int i = 0; i < n; i++)
        dst[i] = a[i] + b[i];
}
```

It cannot prove that `dst` doesn't overlap with `a` or `b`. A write to
`dst[i]` could change the value that `a[i+1]` or `b[i+1]` reads on the next
iteration. To handle this safely the compiler either:

1. Generates **two loop versions** and a runtime overlap check — the vectorized
   path is taken only when the check confirms no aliasing. This adds ~10–20
   instructions of preamble before every call and increases i-cache footprint.
2. Stays **fully scalar** if the compiler's cost model decides the versioned
   approach is not worth it.

Either outcome wastes cycles on alias bookkeeping that the programmer knows is
unnecessary.

---

## The fix

Add the no-alias qualifier to each pointer parameter that the caller guarantees
will not overlap any other pointer parameter:

```c
/* Before */
void add(float *a, float *b, float *dst, int n);

/* After (C) — input buffers const restrict, output restrict */
void add(const float * restrict a,
         const float * restrict b,
         float       * restrict dst,
         int n);

/* After (C++) — use __restrict (also valid under cl.exe) */
void add(const float * __restrict a,
         const float * __restrict b,
         float       * __restrict dst,
         int n);
```

With the qualifier:
- The compiler eliminates the runtime overlap check entirely.
- The loop becomes a single straight-line vectorized body — no scalar fallback,
  no branching preamble.
- `const` on input pointers is a separate but complementary improvement: it
  signals read-only access and prevents accidental writes.

### Guidelines for applying the qualifier

| Pointer role | Qualifier (C / C++) |
|---|---|
| Read-only input | `const float * restrict` / `const float * __restrict` |
| Write-only output | `float * restrict` / `float * __restrict` |
| Read-write in-place (e.g. `scale(float *buf, ...)`) | `float * restrict` / `float * __restrict` |
| Pointer to a scalar parameter (e.g. `int *count`) — never aliased | rarely needed; omit unless profiler confirms overhead |

### Confirming the alias check is gone

Compare the assembly listing before and after (clang-cl emits Intel-syntax
listings with `/FA`):

```
:: Before: look for pointer subtraction + conditional branch before the loop
clang-cl /O2 /FA add.c
:: open add.asm and look for sub/cmp/jb preamble at the start of "add"

:: After: the preamble should be gone; the loop starts immediately
clang-cl /O2 /FA add.c
```

Or disassemble the object/binary directly:

```
llvm-objdump -d --x86-asm-syntax=intel add.obj
```

Or ask the compiler whether it vectorized the loop:

```
clang-cl /O2 /clang:-Rpass=loop-vectorize /clang:-Rpass-missed=loop-vectorize ^
         /clang:-Rpass-analysis=loop-vectorize add.c
:: a "loop not vectorized: cannot prove pointers ... are not aliased" remark
:: before the change, and a "vectorized loop" remark after, confirms the fix
```

---

## Caveats and when not to apply

- **`restrict`/`__restrict` is a correctness contract.** If you add it and the
  caller ever passes overlapping pointers, the behavior is undefined — not just
  slow. Confirm the no-overlap invariant with code review, documentation, or an
  assert before applying.
- **Do not apply to aliased parameters by design.** An in-place filter
  (`filter(float *buf, float *buf, int n)`) is intentionally aliased; adding the
  qualifier would be incorrect.
- **Link-time optimization (`/clang:-flto` / `clang-cl` LTCG)**: the compiler may
  already prove non-aliasing at call sites. The qualifier is still useful for the
  header/declaration alone without LTO.

---

## Verification

1. **Assembly check** — compare the `/FA` listing (or `llvm-objdump -d`) before
   and after; confirm the scalar aliasing fallback and preamble overhead are gone.
2. **Correctness** — run the full test suite. If any test fails after adding the
   qualifier, the caller was passing overlapping pointers — remove it and fix the
   caller instead.
3. **Profiling** — rerun the profiler; the scalar preamble instructions should
   disappear from the hot path.
