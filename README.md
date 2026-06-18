# Performance Patterns Skill

An open-source Agent Skill for performance triage and optimization across
Windows native C/C++, WSL Linux, native Linux, and CUDA/NVIDIA environments.

The skill helps an AI coding agent route a performance request to the right
platform workflow, identify known x86 performance patterns, and apply focused
fix playbooks from source code, profiler snippets, or environment probe output.

This repository is source-first: the skill is the directory
`skills/performance-patterns/`. No zip packaging is required for development or
installation.

## What it covers

- Windows native C/C++: clang-cl/MSVC, VTune, Intel PCM, AMD uProf, ETW/WPA.
- WSL Linux: Linux user space on Windows, WSL filesystem boundaries, WSL CUDA.
- Native Linux: `perf`, flamegraphs, GCC/Clang, DWARF-oriented workflows.
- CUDA/NVIDIA: `nvidia-smi`, driver/toolkit visibility, `nvcc`, Nsight Systems,
  Nsight Compute, host/device bottleneck routing.
- x86 patterns: serial accumulators, SIMD width upgrades, false sharing,
  missing `restrict`, missing `vzeroupper`, spinlocks, condition-variable
  wakeup storms, reader/writer lock conversion, CRC32C, SIMD sort, and related
  algorithm notes.

CUDA support is a triage and routing layer. It helps an agent decide whether the
problem is CUDA setup, host-side CPU code, WSL boundary overhead, data transfer,
kernel launch overhead, or device-kernel behavior. It is not a full CUDA kernel
optimization cookbook.

## Repository layout

```text
skills/performance-patterns/
├── SKILL.md
├── agents/openai.yaml
├── guidelines/
├── library/
├── patterns/
├── references/
├── scripts/
└── triggers/
```

The skill directory intentionally does not contain a README, changelog, or
installation guide. Human-facing project documentation lives at the repository
root so agent context stays lean.

## Installation

Copy the skill directory into the agent-specific user skills directory.

Codex:

```powershell
New-Item -ItemType Directory -Force "$HOME\.codex\skills" | Out-Null
Copy-Item -Recurse .\skills\performance-patterns "$HOME\.codex\skills\"
```

Claude Code:

```powershell
New-Item -ItemType Directory -Force "$HOME\.claude\skills" | Out-Null
Copy-Item -Recurse .\skills\performance-patterns "$HOME\.claude\skills\"
```

Linux or WSL:

```sh
mkdir -p "$HOME/.codex/skills" "$HOME/.claude/skills"
cp -R skills/performance-patterns "$HOME/.codex/skills/"
cp -R skills/performance-patterns "$HOME/.claude/skills/"
```

Invocation:

- Codex: `$performance-patterns`
- Claude Code: `/performance-patterns`

Example prompts:

```text
Use $performance-patterns to review this AVX2 loop for bottlenecks.
```

```text
/performance-patterns My WSL CUDA app sees the GPU but nvcc is missing.
```

## Validation

This repo uses `uv` for local checks. The validation script uses only the Python
standard library.

```powershell
uv run python scripts/validate_skill.py
```

The validator checks:

- `SKILL.md` frontmatter and skill directory naming.
- Absence of human-facing docs inside the skill directory.
- Local Markdown links and code-spanned resource paths.
- Presence of `agents/openai.yaml` metadata.

If you also have the Codex `skill-creator` skill installed, run its
`quick_validate.py` against `skills/performance-patterns` as an additional
compatibility check.

## Development

See [DEVELOPMENT.md](DEVELOPMENT.md) for contribution workflow, test commands,
and release checks.

## License and attribution

MIT. Derived from the MIT-licensed Intel performance skills content. Original
copyright notice is retained in [LICENSE](LICENSE) and [COPYRIGHT.md](COPYRIGHT.md).
