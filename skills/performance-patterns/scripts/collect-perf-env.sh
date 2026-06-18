#!/usr/bin/env sh
# Collect native Linux / WSL / CUDA performance environment facts.

set -u

section() {
  printf '\n## %s\n' "$1"
}

has() {
  command -v "$1" >/dev/null 2>&1
}

section "Linux"
uname -a 2>/dev/null || true
if [ -r /etc/os-release ]; then
  sed -n '1,12p' /etc/os-release
fi
if [ -r /proc/version ]; then
  cat /proc/version
fi
if [ -r /proc/sys/kernel/osrelease ]; then
  osrel=$(cat /proc/sys/kernel/osrelease)
  case "$osrel" in
    *icrosoft*|*WSL*) echo "WSL detected from kernel release: $osrel" ;;
  esac
fi

section "CPU"
if has lscpu; then
  lscpu
else
  grep -m1 'model name' /proc/cpuinfo 2>/dev/null || true
  grep -m1 'flags' /proc/cpuinfo 2>/dev/null || true
fi

section "Toolchains"
for tool in gcc g++ clang clang++ cmake ninja make python3 uv perf; do
  if has "$tool"; then
    printf '%s -> %s\n' "$tool" "$(command -v "$tool")"
    "$tool" --version 2>&1 | sed -n '1,3p'
  else
    printf '%s -> not found\n' "$tool"
  fi
done

section "NVIDIA / CUDA"
if has nvidia-smi; then
  printf 'nvidia-smi -> %s\n' "$(command -v nvidia-smi)"
  nvidia-smi -L 2>&1 || true
  nvidia-smi --query-gpu=name,driver_version,memory.total --format=csv,noheader 2>&1 || true
else
  echo "nvidia-smi -> not found"
fi

for tool in nvcc nsys ncu; do
  if has "$tool"; then
    printf '%s -> %s\n' "$tool" "$(command -v "$tool")"
    "$tool" --version 2>&1 | sed -n '1,8p'
  else
    printf '%s -> not found\n' "$tool"
  fi
done

section "Filesystem"
pwd
df -h . 2>/dev/null || true
mount 2>/dev/null | sed -n '1,12p' || true
