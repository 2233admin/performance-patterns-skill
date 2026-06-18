<!-- Windows/Linux/WSL/CUDA routing notes for performance-patterns. -->
# Platform routing

Load this file first when the user asks for performance help and the platform is
unclear, mixed, or mentions WSL, Linux, Windows, CUDA, GPU, NVIDIA, Nsight, or
driver/toolkit problems.

## Classify the environment

Ask for or collect these facts before choosing a path:

- OS boundary: Windows native, WSL Linux, native Linux, container, or remote host
- Workload boundary: CPU host code, CUDA device kernels, data transfer, storage,
  networking, or mixed CPU/GPU pipeline
- Toolchain: clang-cl/MSVC, GCC/Clang, nvcc, CMake, Python/PyTorch/TensorFlow
- Profiler data: VTune/uProf/WPA, perf/flamegraph, Nsight Systems, Nsight Compute
- Hardware: CPU model/features, GPU model/driver, CUDA toolkit/runtime versions

Use `scripts/collect-perf-env.ps1` on Windows and
`scripts/collect-perf-env.sh` inside Linux/WSL when the user needs environment
triage.

## Route by platform

| Situation | Load next |
|---|---|
| Windows native C/C++ CPU performance | `PORTING-NOTES.md`, then `triggers/from-source.md` or `triggers/from-profile.md` |
| WSL Linux CPU performance | `references/wsl-linux.md`, then `references/linux-native.md`, then the relevant trigger file |
| Native Linux CPU performance | `references/linux-native.md`, then the relevant trigger file |
| CUDA setup, driver/toolkit, WSL GPU, or GPU profiling | `references/cuda.md`; if CPU host code is also hot, return to the CPU trigger files afterward |
| Mixed Windows host + WSL/container/CUDA | Map each symptom to the boundary where it occurs; do not apply Windows profiler guidance to Linux samples or CUDA kernel metrics |

## Keep boundaries explicit

- Windows and WSL share the physical GPU driver, but the Linux user-space toolkit,
  Python packages, and profilers live inside the distro.
- `nvidia-smi` reports driver capability; `nvcc --version` reports the toolkit
  used to compile CUDA code. Treat mismatches as normal until an error proves
  incompatibility.
- CUDA kernel bottlenecks are not fixed by x86 SIMD patterns. Use CPU patterns
  for host preprocessing, launch overhead, memcpy staging, and postprocessing.
- WSL file I/O can be dominated by crossing `/mnt/c` <-> Linux filesystem
  boundaries. Confirm path location before optimizing code.

## Output format

When reporting, start with the route:

```text
Route: WSL Linux + CUDA
Boundary: Python/PyTorch host launch overhead and CUDA kernels
Next files loaded: references/wsl-linux.md, references/cuda.md
Evidence needed: nvidia-smi, nvcc --version, nsys summary, hot CPU stack
```
