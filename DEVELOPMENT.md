# Development

This repository contains one source skill:

```text
skills/performance-patterns/
```

Keep that directory optimized for agent context. Put project documentation,
release notes, contribution instructions, and repository metadata at the repo
root.

## Requirements

- `uv`
- Python 3.10+
- PowerShell on Windows
- Optional: Claude Code or Codex for smoke tests
- Optional for native code checks: clang-cl/MSVC on Windows, GCC/Clang on Linux,
  CUDA Toolkit and Nsight tools for CUDA environments

## Validate

Run the repository validator:

```sh
uv run python scripts/validate_skill.py
```

Run Codex skill-creator validation when available:

```sh
uv run python /path/to/skill-creator/scripts/quick_validate.py skills/performance-patterns
```

Check the bundled environment probes:

```powershell
powershell -ExecutionPolicy Bypass -File skills/performance-patterns/scripts/collect-perf-env.ps1
```

```sh
sh -n skills/performance-patterns/scripts/collect-perf-env.sh
sh skills/performance-patterns/scripts/collect-perf-env.sh
```

## Smoke test installed skills

Codex:

```text
Use $performance-patterns to triage this Windows, WSL, Linux, or CUDA performance problem.
```

Claude Code:

```sh
claude --print --no-session-persistence -- "/performance-patterns In one sentence, list the supported platforms."
```

## Editing rules

- Keep `SKILL.md` concise and navigational.
- Move platform details into `references/`.
- Move deterministic probes or repeated commands into `scripts/`.
- Keep all reference files one hop from `SKILL.md`; avoid deep reference chains.
- Do not add `README.md`, changelog, installation guides, or release docs inside
  `skills/performance-patterns/`.
- Do not fabricate benchmark numbers, profiler events, library version claims,
  CUDA support matrices, or driver/toolkit compatibility facts.
- Distinguish CPU host optimization from CUDA device-kernel optimization.
- Preserve MIT attribution from the upstream Intel content.

## Release checklist

Before publishing:

- `uv run python scripts/validate_skill.py` passes.
- Codex `quick_validate.py` passes if available.
- Claude Code can invoke `/performance-patterns`.
- Codex can invoke `$performance-patterns`.
- `agents/openai.yaml` still matches the current skill purpose.
- Root README installation commands are accurate.
- No generated build outputs, caches, or local environment folders are committed.
