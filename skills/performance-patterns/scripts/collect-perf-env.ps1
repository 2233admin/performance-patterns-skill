# Collect Windows / WSL / CUDA performance environment facts.

$ErrorActionPreference = "Continue"

function Section($Name) {
    Write-Host ""
    Write-Host "## $Name"
}

Section "Windows"
Get-CimInstance Win32_OperatingSystem |
    Select-Object Caption, Version, BuildNumber, OSArchitecture |
    Format-List
Get-CimInstance Win32_Processor |
    Select-Object Name, Manufacturer, NumberOfCores, NumberOfLogicalProcessors |
    Format-List

Section "Toolchains"
foreach ($tool in "cl", "clang-cl", "clang", "gcc", "cmake", "ninja", "python", "uv") {
    $cmd = Get-Command $tool -ErrorAction SilentlyContinue
    if ($cmd) {
        Write-Host "$tool -> $($cmd.Source)"
    } else {
        Write-Host "$tool -> not found"
    }
}

$vswhere = "C:\Program Files (x86)\Microsoft Visual Studio\Installer\vswhere.exe"
if (Test-Path -LiteralPath $vswhere) {
    $vs = & $vswhere -latest -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath 2>$null
    if ($vs) {
        Write-Host "Visual Studio C++ tools -> $vs"
        $cl = Get-ChildItem -LiteralPath (Join-Path $vs "VC\Tools\MSVC") -Recurse -Filter cl.exe -ErrorAction SilentlyContinue |
            Where-Object { $_.FullName -match "\\bin\\Hostx64\\x64\\cl.exe$" } |
            Select-Object -First 1
        if ($cl) { Write-Host "cl candidate -> $($cl.FullName)" }
    }
}

$llvmClangCl = "C:\Program Files\LLVM\bin\clang-cl.exe"
if (Test-Path -LiteralPath $llvmClangCl) {
    Write-Host "clang-cl candidate -> $llvmClangCl"
}

Section "WSL"
$wsl = Get-Command wsl -ErrorAction SilentlyContinue
if ($wsl) {
    Write-Host "wsl -> $($wsl.Source)"
    $lxss = "HKCU:\Software\Microsoft\Windows\CurrentVersion\Lxss"
    if (Test-Path -LiteralPath $lxss) {
        $foundDistro = $false
        Get-ChildItem -LiteralPath $lxss -ErrorAction SilentlyContinue |
            ForEach-Object {
                $distro = Get-ItemProperty -LiteralPath $_.PSPath -ErrorAction SilentlyContinue
                if ($distro.DistributionName) {
                    $foundDistro = $true
                    Write-Host "registered distro -> $($distro.DistributionName) (WSL $($distro.Version))"
                }
            }
        if ($foundDistro) {
            wsl -l -v 2>&1
        } else {
            Write-Host "registered distros -> none"
        }
    } else {
        Write-Host "registered distros -> none"
    }
} else {
    Write-Host "wsl -> not found"
}

Section "NVIDIA / CUDA"
$smi = Get-Command nvidia-smi -ErrorAction SilentlyContinue
if ($smi) {
    Write-Host "nvidia-smi -> $($smi.Source)"
    nvidia-smi -L 2>&1
    nvidia-smi --query-gpu=name,driver_version,memory.total --format=csv,noheader 2>&1
    nvidia-smi 2>&1 | Select-Object -First 25
} else {
    Write-Host "nvidia-smi -> not found"
}

foreach ($tool in "nvcc", "nsys", "ncu") {
    $cmd = Get-Command $tool -ErrorAction SilentlyContinue
    if ($cmd) {
        Write-Host "$tool -> $($cmd.Source)"
        & $cmd.Source --version 2>&1 | Select-Object -First 8
    } else {
        Write-Host "$tool -> not found"
    }
}

Section "Profiler hints"
Write-Host "Windows CPU: VTune, AMD uProf, WPR/WPA"
Write-Host "Linux CPU: perf, flamegraph, VTune/uProf on Linux"
Write-Host "CUDA: Nsight Systems for timeline, Nsight Compute for kernel details"
