# Changelog

## v0.1.0 - 2026-06-18

Initial public release.

- Ships the `performance-patterns` Agent Skill.
- Supports Windows native C/C++, WSL Linux, native Linux, and CUDA/NVIDIA
  routing.
- Includes pattern playbooks for serial accumulators, SIMD width upgrades, false
  sharing, missing `restrict`, missing `vzeroupper`, spinlocks, condition
  variable wakeup storms, reader/writer lock conversion, CRC32C, SIMD sort, and
  library-version triage.
- Includes Windows and Linux/WSL environment probe scripts.
- Includes repository validation script and GitHub Actions validation workflow.
