# Windows port. Derived from intel/intel-performance-skills (MIT). Original (C) 2026 Intel Corporation.
# Build and run the mutex-to-rwlock benchmark with clang-cl.

param(
    [int]$DurationSec = 3,
    [int]$MaxThreads = 0
)

$ErrorActionPreference = "Stop"

$ScriptDir = Split-Path -Parent $MyInvocation.MyCommand.Path
$Src = Join-Path $ScriptDir "mutex-to-rwlock-bench.c"
$Bin = Join-Path $ScriptDir "mutex-to-rwlock-bench.exe"

$cpu = Get-CimInstance Win32_Processor | Select-Object -First 1
$logical = [int]$env:NUMBER_OF_PROCESSORS
if ($MaxThreads -le 0) {
    $MaxThreads = [Math]::Min($logical, 32)
}

Write-Host "========================================"
Write-Host " mutex-to-rwlock verification benchmark"
Write-Host "========================================"
Write-Host ""
Write-Host "CPU:             $($cpu.Name)"
Write-Host "Logical CPUs:    $logical"
Write-Host "Max threads:     $MaxThreads"
Write-Host "Duration/point:  ${DurationSec}s"
Write-Host ""

$clang = Get-Command clang-cl -ErrorAction SilentlyContinue
if (-not $clang) {
    throw "clang-cl was not found. Install LLVM or Visual Studio C++ Clang tools for Windows."
}

Write-Host "=== Building ==="
& $clang.Source /nologo /O2 /EHsc /std:c++17 /TP $Src /Fe:$Bin
Write-Host "Built: $Bin"
Write-Host ""

foreach ($writePct in 0, 1, 5) {
    Write-Host "--- Write percentage: ${writePct}% ---"
    & $Bin $MaxThreads $DurationSec $writePct
    Write-Host ""
}

Write-Host "Profiling note:"
Write-Host "  For wait-stack evidence, run the mutex and rwlock modes under VTune, AMD uProf, or WPR/WPA:"
Write-Host "    $Bin $MaxThreads $DurationSec 0 mutex"
Write-Host "    $Bin $MaxThreads $DurationSec 0 rwlock"
