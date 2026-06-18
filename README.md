# Performance Patterns Skill

[![Release](https://img.shields.io/github/v/release/2233admin/performance-patterns-skill?display_name=tag)](https://github.com/2233admin/performance-patterns-skill/releases/latest)
[![License: MIT](https://img.shields.io/badge/License-MIT-blue.svg)](LICENSE)

Give Codex or Claude Code a practical performance-engineering playbook for
Windows, WSL, native Linux, and CUDA/NVIDIA problems.

This is an **Agent Skill**: a small directory that teaches an AI coding agent how
to route performance questions, what evidence to ask for, which pattern files to
read, and how to avoid common false fixes.

## 30-second install

Clone the repo, then copy the skill directory into your agent's user skills
folder.

Codex on Windows:

```powershell
git clone https://github.com/2233admin/performance-patterns-skill.git
cd performance-patterns-skill
New-Item -ItemType Directory -Force "$HOME\.codex\skills" | Out-Null
Copy-Item -Recurse .\skills\performance-patterns "$HOME\.codex\skills\"
```

Claude Code on Windows:

```powershell
git clone https://github.com/2233admin/performance-patterns-skill.git
cd performance-patterns-skill
New-Item -ItemType Directory -Force "$HOME\.claude\skills" | Out-Null
Copy-Item -Recurse .\skills\performance-patterns "$HOME\.claude\skills\"
```

Linux or WSL:

```sh
git clone https://github.com/2233admin/performance-patterns-skill.git
cd performance-patterns-skill
mkdir -p "$HOME/.codex/skills" "$HOME/.claude/skills"
cp -R skills/performance-patterns "$HOME/.codex/skills/"
cp -R skills/performance-patterns "$HOME/.claude/skills/"
```

Invoke it like this:

```text
Use $performance-patterns to triage this Windows, WSL, Linux, or CUDA performance problem.
```

```text
/performance-patterns My CUDA app sees the GPU in nvidia-smi, but nvcc is missing.
```

## When to use it

Use this skill when the agent needs to answer one of these questions:

| Situation | What the skill helps with |
|---|---|
| A C/C++ loop is slow | Finds known source patterns such as serial accumulators, missing `restrict`, narrow SIMD, and missing `vzeroupper`. |
| A profile names a hot instruction or symbol | Maps VTune, AMD uProf, ETW/WPA, `perf`, flamegraph, or Nsight clues to a fix playbook. |
| WSL is slower than expected | Separates `/mnt/c` filesystem overhead, WSL `perf` limits, Linux toolchain issues, and WSL CUDA boundaries. |
| Linux scalability collapses | Routes `perf`, `perf c2c`, lock instructions, atomic counters, false sharing, and per-thread aggregation. |
| CUDA setup or runtime behavior is confusing | Separates driver visibility, CUDA Toolkit visibility, H2D/D2H transfer issues, launch overhead, and kernel-level profiling. |

## Supported environments

| Environment | Tools and signals |
|---|---|
| Windows native C/C++ | clang-cl/MSVC, VTune, Intel PCM, AMD uProf, ETW/WPA, PDB/CodeView, Win32 synchronization primitives. |
| WSL Linux | WSL filesystem boundaries, Linux user-space tooling, WSL CUDA, `/mnt/c` pitfalls, distro-local toolchain checks. |
| Native Linux | `perf stat`, `perf record`, `perf report`, `perf annotate`, `perf c2c`, flamegraphs, GCC/Clang, DWARF. |
| CUDA/NVIDIA | `nvidia-smi`, `nvcc`, Nsight Systems, Nsight Compute, driver/toolkit visibility, transfer-vs-kernel routing. |

## Example prompts

Copy one of these into your agent after installation:

```text
Use $performance-patterns to review this dot-product loop:
for (int i = 0; i < n; i++) sum += a[i] * b[i];
```

```text
/performance-patterns WSL builds are slow under /mnt/c, and perf does not seem reliable.
```

```text
Use $performance-patterns: perf report shows lock xadd hot, IPC falls as threads increase.
```

```text
/performance-patterns nvidia-smi sees my GPU, but nvcc/nsys/ncu are not found and H2D copies dominate.
```

## What the skill contains

```text
skills/performance-patterns/
├── SKILL.md                 # agent-facing routing index
├── agents/openai.yaml       # Codex UI metadata
├── triggers/                # source/profile entry points
├── patterns/                # detection and fix playbooks
├── references/              # platform notes: Windows, WSL, Linux, CUDA
├── library/                 # reusable CPU dispatch and CRC32C material
├── scripts/                 # environment probes
└── guidelines/              # checklist for writing new fast code
```

The skill directory intentionally has no README, changelog, or installation
guide. Those files live at the repository root so agent context stays focused.

## What it is not

- It is not a profiler. It tells the agent how to interpret profiler evidence
  and what evidence to collect next.
- It is not a full CUDA kernel optimization handbook. CUDA support focuses on
  setup triage, host/device boundary analysis, transfer behavior, and choosing
  Nsight Systems vs Nsight Compute.
- It does not bundle CUDA, WSL distros, profilers, compilers, or vendor tools.

## Validate locally

The repository uses `uv`, but the validator itself uses only the Python standard
library.

```sh
uv run python scripts/validate_skill.py
```

Optional checks:

```powershell
powershell -ExecutionPolicy Bypass -File skills/performance-patterns/scripts/collect-perf-env.ps1
```

```sh
sh -n skills/performance-patterns/scripts/collect-perf-env.sh
```

## Releases

Install from the source tree above, or browse tagged releases here:

https://github.com/2233admin/performance-patterns-skill/releases

## Contributing

See [CONTRIBUTING.md](CONTRIBUTING.md) and [DEVELOPMENT.md](DEVELOPMENT.md).

Keep human-facing documentation at the repository root. Keep
`skills/performance-patterns/` focused on files an agent should load or execute.

## License and attribution

MIT. Derived from MIT-licensed Intel performance skills content. Original
copyright notice is retained in [LICENSE](LICENSE) and [COPYRIGHT.md](COPYRIGHT.md).
