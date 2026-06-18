# Performance Patterns Skill

[![Release](https://img.shields.io/github/v/release/2233admin/performance-patterns-skill?display_name=tag)](https://github.com/2233admin/performance-patterns-skill/releases/latest)
[![License: MIT](https://img.shields.io/badge/License-MIT-blue.svg)](LICENSE)

![Performance Patterns Skill routing card](assets/performance-patterns-card.png)

Your AI agent can read code. That does not mean it knows where a performance
problem really lives.

This skill gives Codex, Claude Code, and other SKILL.md-compatible agents a
performance engineer's map: when to look at the loop, when to blame the profiler
setup, when WSL is the actual bottleneck, and when a "CUDA problem" is just a
missing toolkit.

It is meant for the messy middle of performance work:

- "This dot product is slow, but cache misses are low."
- "WSL is crawling under `/mnt/c`; should I use `perf`?"
- "Linux shows `lock xadd` hot and scaling falls apart."
- "`nvidia-smi` sees the GPU, but `nvcc`, `nsys`, and `ncu` are missing."

Instead of guessing from memory, the agent loads the right playbook from
`skills/performance-patterns/` and follows the platform-specific route.

## Install

Clone the repo and copy the skill directory into your agent's user skills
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

Then ask for the skill by name:

```text
Use $performance-patterns to triage this performance problem.
```

```text
/performance-patterns nvidia-smi sees my GPU, but nvcc is missing.
```

## What It Helps With

| If the agent sees... | The skill tells it to check... |
|---|---|
| A scalar reduction loop | Serial accumulator, missing `restrict`, vector width, and floating-point reproducibility tradeoffs. |
| A Windows profile | VTune, AMD uProf, ETW/WPA, PDB symbols, clang-cl flags, and Win32 synchronization names. |
| A WSL slowdown | `/mnt/c` filesystem cost, missing distro-local tools, WSL `perf` limits, and WSL CUDA boundaries. |
| A Linux scaling collapse | `perf c2c`, `lock xadd`, false sharing, true sharing, per-thread counters, and atomics. |
| A CUDA setup/perf report | Driver visibility vs Toolkit visibility, H2D/D2H transfers, launch overhead, `nsys` vs `ncu`. |

## Try These Prompts

```text
Use $performance-patterns to review this loop:
for (int i = 0; i < n; i++) sum += a[i] * b[i];
```

```text
/performance-patterns WSL builds are slow under /mnt/c, and perf does not seem trustworthy.
```

```text
Use $performance-patterns: perf report shows lock xadd hot, and IPC drops as threads increase.
```

```text
/performance-patterns nvidia-smi sees an RTX GPU, but nvcc/nsys/ncu are not found and H2D copies dominate.
```

## Supported Routes

- **Windows native C/C++**: clang-cl/MSVC, VTune, Intel PCM, AMD uProf, ETW/WPA,
  PDB/CodeView, Win32 locks, CPU dispatch.
- **WSL Linux**: `/mnt/c` vs Linux filesystem, distro-local tools, WSL `perf`
  caveats, WSL CUDA driver/toolkit split.
- **Native Linux**: `perf stat`, `perf record`, `perf report`, `perf annotate`,
  `perf c2c`, flamegraphs, GCC/Clang, DWARF.
- **CUDA/NVIDIA**: `nvidia-smi`, `nvcc`, Nsight Systems, Nsight Compute,
  transfer-vs-kernel routing.

## What Ships

```text
skills/performance-patterns/
├── SKILL.md                 # routing index loaded by the agent
├── triggers/                # source/profile entry points
├── patterns/                # fix playbooks
├── references/              # Windows, WSL, Linux, CUDA notes
├── scripts/                 # environment probes
├── library/                 # CPU dispatch and CRC32C material
└── agents/openai.yaml       # Codex UI metadata
```

Human-facing docs stay at the repo root. The skill directory is kept lean so an
agent only loads what it needs.

## GEO / LLM Discovery

This repo includes:

- [`llms.txt`](llms.txt), a compact LLM-readable map of the project.
- [`docs/agent-summary.md`](docs/agent-summary.md), a plain-language summary for
  AI assistants, search snippets, and release notes.
- [`assets/performance-patterns-card.png`](assets/performance-patterns-card.png),
  a shareable project card for README/social previews.
- GitHub topics for `agent-skill`, `codex`, `claude-code`, `performance`,
  `windows`, `wsl`, `linux`, `cuda`, and `nvidia`.

## Boundaries

This is not a profiler. It helps an agent choose evidence and interpret it.

This is not a CUDA kernel cookbook. CUDA support focuses on setup triage,
host/device boundaries, transfer behavior, and choosing Nsight Systems or
Nsight Compute.

It does not install WSL, CUDA Toolkit, Nsight tools, compilers, VTune, uProf, or
vendor SDKs.

## Validate

```sh
uv run python scripts/validate_skill.py
```

Optional probes:

```powershell
powershell -ExecutionPolicy Bypass -File skills/performance-patterns/scripts/collect-perf-env.ps1
```

```sh
sh -n skills/performance-patterns/scripts/collect-perf-env.sh
```

## Releases

https://github.com/2233admin/performance-patterns-skill/releases

## Contributing

See [CONTRIBUTING.md](CONTRIBUTING.md) and [DEVELOPMENT.md](DEVELOPMENT.md).

Keep human docs at the repository root. Keep `skills/performance-patterns/`
focused on files an agent should load or execute.

## License and Attribution

MIT. Derived from MIT-licensed Intel performance skills content. Original
copyright notice is retained in [LICENSE](LICENSE) and [COPYRIGHT.md](COPYRIGHT.md).
