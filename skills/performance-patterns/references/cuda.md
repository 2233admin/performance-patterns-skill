<!-- CUDA notes for performance-patterns. -->
# CUDA / NVIDIA performance and setup triage

Use this file when the user mentions CUDA, NVIDIA, GPU acceleration, PyTorch or
TensorFlow GPU, `nvcc`, `nvidia-smi`, Nsight Systems, Nsight Compute, WSL GPU,
driver/toolkit mismatch, kernel occupancy, memory transfer, or GPU profiling.

Primary references:

- NVIDIA CUDA on WSL User Guide: <https://docs.nvidia.com/cuda/wsl-user-guide/index.html>
- NVIDIA CUDA Installation Guide for Microsoft Windows: <https://docs.nvidia.com/cuda/cuda-installation-guide-microsoft-windows/index.html>
- Microsoft CUDA on WSL guide: <https://learn.microsoft.com/en-us/windows/ai/directml/gpu-cuda-in-wsl>
- NVIDIA CUDA on WSL developer page: <https://developer.nvidia.com/cuda/wsl>

## Separate setup from performance

Setup symptoms:

- `nvidia-smi` missing or fails
- `nvcc` missing
- PyTorch/TensorFlow cannot see CUDA
- driver/runtime/toolkit version errors
- WSL cannot see the GPU

Performance symptoms:

- low GPU utilization
- high host-to-device/device-to-host copy time
- many tiny kernel launches
- low occupancy, memory throughput, or SM efficiency
- CPU host preprocessing/postprocessing is hot

## Minimum evidence

Windows:

```powershell
nvidia-smi
nvidia-smi -L
where nvcc
where nsys
where ncu
```

Linux/WSL:

```bash
nvidia-smi
nvcc --version
which nsys ncu nvcc
python - <<'PY'
try:
    import torch
    print("torch", torch.__version__, "cuda", torch.version.cuda,
          "available", torch.cuda.is_available())
except Exception as e:
    print("torch check failed:", e)
PY
```

## Profiling route

| Question | Tool |
|---|---|
| Is time on CPU launch/preprocess/copy/kernel? | Nsight Systems (`nsys`) |
| Why is one kernel slow? | Nsight Compute (`ncu`) |
| Is the model/framework using GPU? | Framework checks + `nvidia-smi` |
| Is host C/C++ code hot? | Return to CPU trigger files for x86 patterns |

## Common interpretation rules

- `nvidia-smi` CUDA version is the maximum CUDA runtime capability exposed by
  the driver, not proof that `nvcc` or a CUDA Toolkit is installed.
- `nvcc --version` is the toolkit compiler version used to build CUDA code.
- WSL uses the Windows NVIDIA driver; install the CUDA Toolkit inside WSL only
  when Linux build tools or `nvcc` are needed there.
- Do not apply CPU SIMD fixes to CUDA kernels. For CUDA kernels, reason about
  memory coalescing, occupancy, register pressure, shared memory, tensor cores,
  warp divergence, launch overhead, streams, and transfer overlap.

## Output format

```text
CUDA route:
- Setup or performance:
- Boundary: Windows / WSL / native Linux / container:
- Driver visibility:
- Toolkit visibility:
- Profiler evidence:
- Next action:
```
