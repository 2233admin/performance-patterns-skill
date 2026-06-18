# Agent Summary

Performance Patterns Skill is an Agent Skill for performance triage. It is built
for Codex, Claude Code, and other agents that understand a `SKILL.md` directory.

The core idea is simple: performance issues are easy to misroute. A slow loop, a
bad profile, a WSL filesystem boundary, and a missing CUDA Toolkit can all look
like "the code is slow" to a general agent. This skill gives the agent a routing
map and focused playbooks.

## Primary Use Cases

- Review C/C++ source for known x86 performance patterns.
- Interpret profiler snippets from Windows, Linux, WSL, or CUDA contexts.
- Distinguish Windows-native CPU issues from WSL boundary issues.
- Distinguish CUDA driver visibility from CUDA Toolkit availability.
- Choose Nsight Systems for timeline/transfer/launch questions and Nsight
  Compute for kernel-detail questions.

## Supported Platforms

- Windows native C/C++ with clang-cl/MSVC, VTune, AMD uProf, Intel PCM, ETW/WPA,
  PDB/CodeView, and Win32 synchronization primitives.
- WSL Linux with filesystem boundary checks, distro-local toolchain checks, WSL
  `perf` caveats, and WSL CUDA notes.
- Native Linux with `perf stat`, `perf record`, `perf report`, `perf annotate`,
  `perf c2c`, flamegraphs, GCC/Clang, and DWARF.
- CUDA/NVIDIA with `nvidia-smi`, `nvcc`, Nsight Systems, Nsight Compute, driver
  vs toolkit visibility, transfer-vs-kernel routing, and host/device boundaries.

## What The Agent Should Load

Start at `skills/performance-patterns/SKILL.md`.

If the platform is unclear, or the user mentions WSL, Linux, CUDA, NVIDIA,
Nsight, driver/toolkit mismatch, containers, or GPU visibility, load
`skills/performance-patterns/references/platform-routing.md` first.

If the user provides source code, load `triggers/from-source.md`.

If the user provides profiler output, load `triggers/from-profile.md`.

If the user asks for new performance-sensitive code, load `guidelines/new-code.md`.

## Example Queries

- "Use $performance-patterns to review this dot-product loop."
- "/performance-patterns WSL builds are slow under /mnt/c."
- "Use $performance-patterns: perf report shows lock xadd hot."
- "/performance-patterns nvidia-smi sees the GPU but nvcc is missing."

## Boundaries

This skill does not install tools. It does not replace profilers. It does not
claim CUDA Toolkit compatibility from `nvidia-smi` alone. It does not apply CPU
SIMD fixes to CUDA kernels.
