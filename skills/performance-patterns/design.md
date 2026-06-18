<!-- Windows port. Derived from intel/intel-performance-skills (MIT). Original (C) 2026 Intel Corporation. -->
# Performance Patterns — Design Document

This file records the architectural decisions for the `performance-patterns` skill.
Update it whenever a structural decision is made or revised.

---

## Goals

- Provide a single skill that takes a user from symptom (profile signal or bad
  source code) all the way to a working fix — without requiring other skills to
  be installed.
- Grow gracefully: adding a new pattern should require no structural changes.
- Keep context load minimal: agents load only what is relevant to their current
  situation (profile data vs. source code; detection vs. implementation).

---

## Directory layout

```
performance-patterns/
├── SKILL.md                    ← routing logic only; no pattern content
├── design.md                   ← this file
├── triggers/
│   ├── from-profile.md         ← pattern identification from profiling output
│   └── from-source.md          ← pattern identification from source code
├── guidelines/
│   └── new-code.md             ← write-time checklist for new performance-sensitive code
├── patterns/
│   ├── <name>.md               ← detection + root cause + fix (or fix summary)
│   └── <name>-impl.md          ← full implementation guide (only when fix > ~150 lines)
└── library/
    └── <capability>.md         ← reusable implementation modules (shared across patterns)
```

---

## Three-tier loading

1. **`SKILL.md`** — always in context; contains only the routing decision.
   Three contexts: load `triggers/from-profile.md`, `triggers/from-source.md`,
   or `guidelines/new-code.md` based on whether the agent has profiling data,
   is reviewing existing code, or is writing new code.
2. **Trigger / guideline file** — loaded once to identify which pattern applies
   (trigger files) or to get the write-time checklist (guideline file). Separated
   by context so agents with profile data never load source-code triggers and
   vice versa. This matters as the catalog grows to 20+ patterns.
3. **Pattern file + optional impl file** — demand-loaded after a pattern is
   identified. The pattern file always covers detection and root cause. The
   impl file is loaded separately only when the agent is about to write the fix.

The `guidelines/new-code.md` file is a write-time checklist that cross-references
`patterns/` files for rationale. It is the inverted form of the patterns catalog:
the same knowledge reformatted as "do this from the start" rather than "here's
what's wrong and how to fix it".

---

## Pattern file anatomy

Every `patterns/<name>.md` must contain these sections, in order:

1. **When to apply** — source code signals and/or profiling signals
2. **Why this is slow** — root cause; motivates the fix without being a tutorial
3. **The fix** — step-by-step resolution with code examples
4. **Verification** — how to confirm the fix worked
5. **Presenting this to the user** — before/after structure, what to highlight

---

## Two-file split rule

Keep detection and fix in **one file** until the fix section alone would exceed
roughly **150 lines**. At that point, split:

```
patterns/<name>.md        ← detection + root cause + fix *summary* + link to impl
patterns/<name>-impl.md   ← full implementation: algorithms, code templates, edge cases
```

The impl file lives alongside the pattern file (not in a separate directory) so
the relationship is obvious. An agent doing detection reads `<name>.md` and
frequently never needs `<name>-impl.md`. An agent writing the fix loads it
on demand.

---

## Three classes of pattern

**Class 1 — Self-contained** *(TTAS, false-sharing, per-cpu-stats)*
Fix is explanation + code snippets that fit in the main file. Single-file
structure. No split unless the pattern grows substantially.

**Class 2 — Complex implementation** *(SIMD upconversion, fast CRC32C)*
Detection is compact; implementation is a multi-step algorithm (hundreds of
lines). Use the two-file split. The `<name>.md` carries detection and a
self-contained quick fix for simple cases; `<name>-impl.md` carries the full
algorithm, edge cases, and dispatch wiring.

**Class 3 — Reference-backed** *(library-version-upgrade, known algorithms)*
Detection lives in a pattern or trigger file; the growing data table lives in
`references/`. This keeps `SKILL.md` and trigger files small while preserving a
single place to update facts that need primary-source verification.

---

## The `library/` directory

Reusable implementation modules that apply to **two or more patterns**. A library
file is a standalone how-to guide — not tied to any single pattern's detection
story. Pattern files (or impl files) reference library files when they need the
shared capability.

### Current library

| File | Purpose | Used by |
|------|---------|---------|
| `library/cpu-dispatch.md` | Runtime CPU dispatch: manual function-pointer dispatch with `__builtin_cpu_supports` or explicit CPUID + `_xgetbv` | simd-upconversion, parallel-accumulator, fast-crc32c, any future multi-variant pattern |

### Adding a library module

Create a library module when:
- The same implementation technique is needed by two or more patterns
- The technique is generic enough that it could apply to future patterns not yet written
- Writing it inline in each pattern file would create duplication that would diverge

Name the file after the technique, not the pattern: `cpu-dispatch.md` not
`simd-dispatch.md`. Add it to the table above and reference it from the relevant
pattern files.

### Current references

| File | Purpose |
|------|---------|
| `references/library-versions.md` | Known library symbols with a newer high-performance version; used by the library-version-upgrade pattern |
| `references/known-algorithms.md` | Compact index: algorithm name → common function names. Inlined into trigger files so detection costs no extra file load; add a row here when adding a new algorithm. |
| `references/known-algorithms-impl.md` | Per-algorithm implementation details: ISA levels, dispatch guards, key notes. Demand-loaded only after a function name match is confirmed — do not load speculatively. |

### Adding a reference file

Create a reference file when data needs to grow independently of pattern
logic — versioned library lists, algorithm catalogs, CPU feature tables.
Name the file after what it indexes, not the pattern that reads it.

The future `windows-perf` skill owns data collection and hotspot identification:
Intel VTune / Intel PCM for Intel systems, AMD uProf for AMD systems, and ETW/WPA
as a vendor-neutral fallback. When it identifies a known pattern, it can invoke
`performance-patterns`. This skill must also remain standalone for source-only
review.

### CPU feature validation

Any dispatch code generated by this skill must be checked against the exact
instructions used by the guarded variant. Use `__builtin_cpu_supports` when
possible; if explicit CPUID is used, include `_xgetbv` for AVX and AVX-512
OS-enablement. A dedicated CPUID validation skill may be used when available,
but the pattern files must remain usable without it.

---

## Trigger file maintenance

Each trigger file (`triggers/from-profile.md`, `triggers/from-source.md`)
contains:
1. A **quick-match table** — one row per pattern, key signal → file
2. A **description paragraph** per pattern — 4–8 sentences, enough to confirm
   a match without opening the pattern file

When adding a pattern, both trigger files must be updated. The tables are the
agent's primary lookup — keep them tight and scannable.
