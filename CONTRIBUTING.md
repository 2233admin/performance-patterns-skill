# Contributing

Thanks for improving the performance-patterns skill.

## Workflow

1. Keep changes scoped to the skill behavior or repository maintenance.
2. Put agent-facing instructions inside `skills/performance-patterns/`.
3. Put human-facing project docs at the repository root.
4. Run `uv run python scripts/validate_skill.py`.
5. Include the validation output in the pull request.

## Review focus

Reviews should prioritize:

- Correct platform routing for Windows, WSL, native Linux, and CUDA/NVIDIA.
- Accurate profiler/toolchain vocabulary.
- No fabricated benchmark numbers or compatibility claims.
- Concise `SKILL.md` frontmatter and body.
- Valid local links and install instructions.

## Attribution

This project derives from MIT-licensed Intel performance skills content. Preserve
the MIT license notice and existing attribution comments when editing derived
files.
