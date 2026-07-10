# Performance Patterns Skill

[![Release](https://img.shields.io/github/v/release/2233admin/performance-patterns-skill?display_name=tag)](https://github.com/2233admin/performance-patterns-skill/releases/latest)
[![License: MIT](https://img.shields.io/badge/License-MIT-blue.svg)](LICENSE)

[中文](#中文) · [English](#english)

![Performance Patterns Skill routing card](assets/performance-patterns-card.png)

## 中文

让 Codex、Claude Code 等 AI 编程助手知道：性能问题到底该从哪里查起。

代码“跑得慢”不一定是算法的问题。瓶颈也可能来自错误的 profiling 方式、WSL 文件系统边界、线程争用，或 CUDA Toolkit 根本没有安装完整。Performance Patterns Skill 会先判断问题属于哪条路线，再加载对应的排查手册，而不是凭印象给出一串优化建议。

它不只用于“系统优化”。只要能提供源码、性能报告或运行环境信息，就可以用它排查**游戏、游戏引擎、桌面软件、服务端程序、计算工具和其他应用**的运行效率。对于《三角洲行动》这类闭源游戏，它可以结合帧率、CPU/GPU 占用、系统环境和 profiling 结果帮助定位方向；如果能拿到自研游戏或程序的源码，还可以继续检查线程、SIMD、内存访问和热点实现。

### 它能帮你解决什么

- **代码审查**：识别串行累加器、伪共享、缺少 `restrict`、`vzeroupper`、SIMD 宽度不足等常见问题。
- **性能报告分析**：解读 VTune、AMD uProf、ETW/WPA、Linux `perf`、火焰图和 Nsight 提供的线索。
- **游戏与普通程序**：排查掉帧、CPU/GPU 利用率异常、线程扩展不佳、计算热点和运行环境问题。
- **Windows / WSL / Linux 路由**：区分代码瓶颈、工具链问题与 `/mnt/c` 带来的 WSL 文件系统开销。
- **CUDA 环境排查**：区分驱动可见、Toolkit 可用、数据传输过多、启动开销和内核本身的问题。

如果你遇到下面这些情况，这个 Skill 通常能派上用场：

```text
这个点积循环很慢，但缓存未命中并不高。
WSL 在 /mnt/c 下编译特别慢，perf 的结果也不太可信。
perf report 里 lock xadd 很热，线程越多反而越慢。
nvidia-smi 能看到显卡，但找不到 nvcc、nsys 和 ncu。
三角洲行动或其他游戏出现掉帧、卡顿，CPU/GPU 占用看起来不正常。
自己的游戏、引擎或桌面程序运行很慢，想结合源码和 profiler 找到热点。
```

### 30 秒安装

只需把 `skills/performance-patterns` 复制到你正在使用的 AI 编程助手目录。无需安装 Python 包，也不会改动系统环境。

#### Codex（Windows PowerShell）

```powershell
git clone https://github.com/2233admin/performance-patterns-skill.git
cd performance-patterns-skill
New-Item -ItemType Directory -Force "$HOME\.codex\skills" | Out-Null
Copy-Item -Recurse -Force .\skills\performance-patterns "$HOME\.codex\skills\"
Test-Path "$HOME\.codex\skills\performance-patterns\SKILL.md"
```

最后一行返回 `True`，说明安装成功。重新打开 Codex 会话后即可使用。

#### Claude Code（Windows PowerShell）

```powershell
git clone https://github.com/2233admin/performance-patterns-skill.git
cd performance-patterns-skill
New-Item -ItemType Directory -Force "$HOME\.claude\skills" | Out-Null
Copy-Item -Recurse -Force .\skills\performance-patterns "$HOME\.claude\skills\"
Test-Path "$HOME\.claude\skills\performance-patterns\SKILL.md"
```

最后一行返回 `True`，说明安装成功。重新打开 Claude Code 会话后即可使用。

#### Codex 或 Claude Code（Linux / WSL）

下面的命令会同时安装到两个目录；如果只使用其中一个工具，保留对应的 `cp` 命令即可。

```sh
git clone https://github.com/2233admin/performance-patterns-skill.git
cd performance-patterns-skill
mkdir -p "$HOME/.codex/skills" "$HOME/.claude/skills"
cp -R skills/performance-patterns "$HOME/.codex/skills/"
cp -R skills/performance-patterns "$HOME/.claude/skills/"
test -f "$HOME/.codex/skills/performance-patterns/SKILL.md" && echo "Codex: installed"
test -f "$HOME/.claude/skills/performance-patterns/SKILL.md" && echo "Claude Code: installed"
```

已安装旧版本时，重新执行复制命令即可覆盖更新。

### 第一次使用

在 Codex 中：

```text
Use $performance-patterns to review this loop:
for (int i = 0; i < n; i++) sum += a[i] * b[i];
```

在 Claude Code 中：

```text
/performance-patterns nvidia-smi 能看到 GPU，但 nvcc 不存在，请帮我排查。
```

你也可以直接粘贴 profiler 摘要、相关源码或环境信息。Skill 会根据输入选择“源码审查”“性能报告”或“环境排查”路线，并要求用测量结果验证优化是否有效。

### 工作方式

```text
你的问题
   ↓
判断平台与症状：Windows / WSL / Linux / CUDA
   ↓
选择入口：源码、profiling 报告或新代码
   ↓
加载匹配的性能模式与修复步骤
   ↓
修改并重新测量
```

Skill 采用按需加载：助手不会一次读完全部资料，只会打开当前问题需要的路由、模式和实现说明。

### 支持范围

| 场景 | 可提供的排查方向 |
|---|---|
| Windows 原生 C/C++ | clang-cl/MSVC、VTune、AMD uProf、ETW/WPA、PDB/CodeView、Win32 同步原语、CPU dispatch |
| WSL Linux | `/mnt/c` 与 Linux 文件系统差异、发行版内工具链、WSL `perf` 限制、WSL CUDA 边界 |
| 原生 Linux | `perf stat/record/report/annotate/c2c`、火焰图、GCC/Clang、DWARF |
| CUDA / NVIDIA | 驱动与 Toolkit 可见性、H2D/D2H 传输、kernel launch、Nsight Systems 与 Nsight Compute 的选择 |

### 使用边界

- 它是**排查与优化手册**，不是 profiler，也不会替代实际测量。
- 它不会安装 WSL、CUDA Toolkit、Nsight、编译器、VTune、uProf 或厂商 SDK。
- CUDA 部分主要处理环境、主机/设备边界、传输与工具选择，不是 CUDA 内核代码大全。
- 对《三角洲行动》等闭源游戏，它不能直接修改游戏内部代码；能做的是根据可获得的帧率、资源占用、系统环境和性能采样缩小问题范围。
- 优化建议可能改变浮点结果的可复现性或增加代码复杂度；Skill 会要求明确这些取舍并用基准测试验证。

### 常见问题

<details>
<summary><strong>必须同时安装 Codex 和 Claude Code 版本吗？</strong></summary>

不需要。两者使用的是同一份 Skill，只复制到你实际使用的工具目录即可。

</details>

<details>
<summary><strong>安装后为什么没有自动触发？</strong></summary>

先重新打开一个会话，再明确使用 `$performance-patterns`（Codex）或 `/performance-patterns`（Claude Code）调用。还不生效时，确认目标目录中存在 `performance-patterns/SKILL.md`。

</details>

<details>
<summary><strong>能用来优化《三角洲行动》或其他游戏吗？</strong></summary>

可以用于性能排查，但效果取决于你能提供的证据。闭源游戏通常无法直接改代码，Skill 会先分析掉帧表现、CPU/GPU 占用、系统与驱动环境、后台竞争和可获得的性能报告；自研游戏或有源码的程序则可以继续定位线程、内存、SIMD 和算法热点。它不是“一键加速器”，不会承诺无依据地提高帧率。

</details>

<details>
<summary><strong>没有 profiler 数据也能用吗？</strong></summary>

可以。粘贴相关源码并说明平台、编译器和当前现象，Skill 会从源码审查路线开始。但在真正修改前，最好先建立可重复的基准。

</details>

---

## English

Give Codex, Claude Code, and other AI coding agents a reliable starting point for performance work.

“The code is slow” does not always mean the algorithm is wrong. The real problem may be misleading profiling, a WSL filesystem boundary, lock contention, or an incomplete CUDA Toolkit installation. Performance Patterns Skill routes the problem first, then loads the relevant playbook instead of guessing from memory.

This is not limited to “system optimization.” With source code, a performance report, or useful environment details, it can help investigate the runtime efficiency of **games, game engines, desktop applications, backend services, compute tools, and other software**. For a closed-source game such as *Delta Force*, it can use frame-time symptoms, CPU/GPU utilization, environment details, and available profiles to narrow the problem. With your own game or application source, it can continue into threading, SIMD, memory access, and hotspot implementation.

### What it helps with

- **Source review:** detect serial accumulators, false sharing, missing `restrict` or `vzeroupper`, narrow SIMD, and other known patterns.
- **Profile interpretation:** work from VTune, AMD uProf, ETW/WPA, Linux `perf`, flamegraphs, or Nsight evidence.
- **Games and general applications:** investigate frame drops, abnormal CPU/GPU utilization, poor thread scaling, compute hotspots, and environment issues.
- **Windows / WSL / Linux routing:** separate code bottlenecks from toolchain problems and `/mnt/c` filesystem overhead.
- **CUDA triage:** distinguish driver visibility, Toolkit availability, transfer overhead, launch overhead, and kernel-level issues.

### Install in 30 seconds

Copy `skills/performance-patterns` into the user skills directory for the agent you use. This does not install a Python package or modify your system toolchain.

#### Codex on Windows

```powershell
git clone https://github.com/2233admin/performance-patterns-skill.git
cd performance-patterns-skill
New-Item -ItemType Directory -Force "$HOME\.codex\skills" | Out-Null
Copy-Item -Recurse -Force .\skills\performance-patterns "$HOME\.codex\skills\"
Test-Path "$HOME\.codex\skills\performance-patterns\SKILL.md"
```

`True` means the files are in place. Start a new Codex session before using the skill.

#### Claude Code on Windows

```powershell
git clone https://github.com/2233admin/performance-patterns-skill.git
cd performance-patterns-skill
New-Item -ItemType Directory -Force "$HOME\.claude\skills" | Out-Null
Copy-Item -Recurse -Force .\skills\performance-patterns "$HOME\.claude\skills\"
Test-Path "$HOME\.claude\skills\performance-patterns\SKILL.md"
```

`True` means the files are in place. Start a new Claude Code session before using the skill.

#### Codex or Claude Code on Linux / WSL

The example installs both copies. Keep only the `cp` command for the agent you use if you do not need both.

```sh
git clone https://github.com/2233admin/performance-patterns-skill.git
cd performance-patterns-skill
mkdir -p "$HOME/.codex/skills" "$HOME/.claude/skills"
cp -R skills/performance-patterns "$HOME/.codex/skills/"
cp -R skills/performance-patterns "$HOME/.claude/skills/"
test -f "$HOME/.codex/skills/performance-patterns/SKILL.md" && echo "Codex: installed"
test -f "$HOME/.claude/skills/performance-patterns/SKILL.md" && echo "Claude Code: installed"
```

To update an existing installation, pull or clone the latest release and copy the directory again.

### First use

Codex:

```text
Use $performance-patterns to review this loop:
for (int i = 0; i < n; i++) sum += a[i] * b[i];
```

Claude Code:

```text
/performance-patterns nvidia-smi sees my GPU, but nvcc is missing.
```

You can also paste a profiler summary, relevant source code, or environment details. The skill selects a source-review, profile-analysis, or environment-triage route and asks for measurement before and after a change.

### How it works

```text
Your performance problem
   ↓
Route the platform: Windows / WSL / Linux / CUDA
   ↓
Choose the entry point: source, profile, or new code
   ↓
Load the matching pattern and fix playbook
   ↓
Change, measure, and verify
```

The skill uses progressive loading. Your agent reads only the routing notes, pattern, and implementation details needed for the current problem.

### Supported routes

| Route | What the skill covers |
|---|---|
| Windows native C/C++ | clang-cl/MSVC, VTune, AMD uProf, ETW/WPA, PDB/CodeView, Win32 synchronization, CPU dispatch |
| WSL Linux | `/mnt/c` filesystem cost, distro-local tools, WSL `perf` caveats, WSL CUDA boundaries |
| Native Linux | `perf stat/record/report/annotate/c2c`, flamegraphs, GCC/Clang, DWARF |
| CUDA / NVIDIA | Driver vs Toolkit visibility, H2D/D2H transfers, kernel launch, Nsight Systems vs Nsight Compute |

### Boundaries

- This is a **triage and optimization playbook**, not a profiler. Measurements still decide whether a change worked.
- It does not install WSL, CUDA Toolkit, Nsight, compilers, VTune, uProf, or vendor SDKs.
- CUDA coverage focuses on setup, host/device boundaries, transfers, and tool selection rather than serving as a CUDA kernel cookbook.
- For closed-source games such as *Delta Force*, it cannot modify internal game code. It can use the evidence available to narrow the bottleneck and identify the next measurement or environment check.
- Some optimizations trade floating-point reproducibility or code simplicity for speed. The playbooks make those trade-offs explicit.

---

## Repository layout / 项目结构

```text
skills/performance-patterns/
├── SKILL.md                 # Agent entry point and routing index / 助手入口与路由索引
├── triggers/                # Source and profile entry points / 源码与报告入口
├── patterns/                # Detection and fix playbooks / 性能模式与修复手册
├── references/              # Platform-specific notes / 平台说明
├── scripts/                 # Environment probes / 环境探测脚本
├── library/                 # Reusable CPU dispatch and CRC32C material
└── agents/openai.yaml       # Codex UI metadata
```

Human-facing documentation stays outside the skill directory so agents only load what they need.

面向用户的文档放在 Skill 目录之外，避免 AI 助手加载与当前任务无关的内容。

## Development and validation / 开发与验证

Validate links, metadata, and the skill tree:

检查链接、元数据和 Skill 目录结构：

```sh
uv run python scripts/validate_skill.py
```

Optional environment probes / 可选环境探测：

```powershell
powershell -ExecutionPolicy Bypass -File skills/performance-patterns/scripts/collect-perf-env.ps1
```

```sh
sh -n skills/performance-patterns/scripts/collect-perf-env.sh
```

See [CONTRIBUTING.md](CONTRIBUTING.md) and [DEVELOPMENT.md](DEVELOPMENT.md) before contributing.

参与贡献前请阅读 [CONTRIBUTING.md](CONTRIBUTING.md) 与 [DEVELOPMENT.md](DEVELOPMENT.md)。

## Releases / 版本发布

[View the latest release / 查看最新版本](https://github.com/2233admin/performance-patterns-skill/releases/latest)

## License and attribution / 许可证与署名

MIT licensed. Derived from MIT-licensed Intel performance skills content. The original notice is retained in [LICENSE](LICENSE) and [COPYRIGHT.md](COPYRIGHT.md).

本项目采用 MIT 许可证，并基于 Intel 以 MIT 许可证发布的性能技能内容衍生。原始版权声明保留在 [LICENSE](LICENSE) 和 [COPYRIGHT.md](COPYRIGHT.md) 中。
