<!-- WSL notes for performance-patterns. -->
# WSL Linux performance

Use this file when the workload runs inside Windows Subsystem for Linux.

## First checks

Inside WSL:

```bash
uname -a
cat /proc/version
cat /etc/os-release
pwd
mount | head
```

From Windows:

```powershell
wsl -l -v
wsl --status
```

## WSL-specific traps

- Files under `/mnt/c`, `/mnt/d`, etc. cross the Windows/Linux filesystem
  boundary. For build trees, datasets, and benchmark scratch space, prefer the
  Linux filesystem (`~/project`, `/home/...`) before optimizing code.
- PMU/perf availability can differ from native Linux. If `perf` cannot access
  counters, fall back to wall-clock benchmarks, language profilers, or vendor
  tools that support WSL.
- Windows Defender, indexing, and host filesystem activity can affect workloads
  that touch Windows-mounted paths.
- WSL CUDA uses the Windows NVIDIA driver with Linux user-space CUDA components
  inside the distro. Do not install a Linux kernel-mode NVIDIA driver inside WSL.
- Container GPU access adds another boundary; collect both WSL and container
  environment details.

## Route after WSL checks

- CPU-bound C/C++ inside WSL: load `references/linux-native.md`, then the relevant
  trigger file.
- CUDA inside WSL: load `references/cuda.md` next.
- Windows process calling into WSL or vice versa: identify the boundary cost
  first; x86 loop optimization may be irrelevant if IPC/file transfer dominates.
