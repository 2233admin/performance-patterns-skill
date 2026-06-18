<!-- Windows port. Derived from intel/intel-performance-skills (MIT). Original (C) 2026 Intel Corporation. -->
# Pattern: library version / deployment upgrade

## When to apply

Apply when a function from a **DLL not owned by the application** appears in the
hot path of a VTune, AMD uProf, WPA, or flamegraph profile, and the DLL or symbol
appears in `references/library-versions.md`.

This is deliberately narrower than the Linux upstream pattern. Windows does not
have a single distribution-owned `.so` upgrade path, and system DLLs, MSVC
runtime DLLs, and vendored third-party DLLs have different servicing models. Do
not infer a version-performance relationship unless the reference file records a
verified source.

## Why it matters

Library and runtime updates accumulate targeted optimizations, security fixes,
and reliability fixes that are invisible to application code. On Windows, a
common failure mode is an app-local or bundled DLL shadowing a newer centrally
serviced DLL. A profile can then show time in a hot library routine even though
the application itself has no algorithmic bug to fix.

## Detection

### Step 1 - Identify the hot DLL symbol

From the profiler, record:

- the symbol or function name, if symbols are available
- the module name (`ucrtbase.dll`, `vcruntime140.dll`, `msvcp140.dll`,
  `libcrypto-3-x64.dll`, `zlib1.dll`, etc.)
- the full loaded path, because app-local DLLs can shadow system copies

In PowerShell, inspect loaded modules for a running process:

```powershell
Get-Process -Id <pid> |
  Select-Object -ExpandProperty Modules |
  Select-Object ModuleName, FileName, FileVersionInfo
```

For a binary on disk, inspect imports:

```powershell
dumpbin /DEPENDENTS app.exe
```

### Step 2 - Look up the DLL / symbol

Read `references/library-versions.md` and check whether the DLL or hot symbol
matches a row.

- **Match found**: follow the version/deployment check in that row.
- **No match**: this pattern does not apply; continue with source-level
  performance analysis.
- **TODO row**: report that the DLL is a candidate, but the skill has no verified
  minimum version yet. Do not invent a recommendation.

### Step 3 - Detect the loaded version and deployment mode

Use the primitives from `references/library-versions.md`. The generic Windows
file-version check is:

```powershell
(Get-Item -LiteralPath "C:\path\to\module.dll").VersionInfo |
  Select-Object FileVersion, ProductVersion, CompanyName, FileDescription
```

Also record whether the DLL was loaded from:

- `%SystemRoot%\System32` / `%SystemRoot%\SysWOW64` (central/system copy)
- the application directory (app-local or vendored copy)
- a package/runtime directory (for example a Python, Node, or game runtime)

### Step 4 - Compare and report

When a verified row has a recommended state or minimum version, compare the
loaded DLL against it and report precisely:

```text
Library deployment gap detected
-------------------------------
Hot symbol : memcpy
Module     : ucrtbase.dll
Loaded from: C:\app\ucrtbase.dll
Version    : 10.0.x.y
Reference  : Prefer centrally serviced UCRT unless app-local is required
Reason     : Microsoft supports app-local UCRT, but does not recommend it for
             performance and security servicing.
Next step  : Test with the system-serviced UCRT or current Windows SDK redist.
```

If the loaded version/deployment already matches the reference:

```text
Library version check: OK
Module     : msvcp140.dll
Loaded from: C:\Windows\System32\msvcp140.dll
Reference  : Current centrally deployed Visual C++ Redistributable

The runtime deployment is not an obvious version gap. If this symbol is still
hot, continue profiling inside the caller or consider replacing the algorithm.
```

## Presenting to the user

- State the loaded path and version, not just the DLL name.
- Separate **verified recommendations** from **TODO candidates**.
- Do not prescribe a package-manager command; Windows deployment depends on the
  product installer, enterprise policy, and whether app-local deployment is
  required.
- If the installed/runtime version already meets the reference, say so and move
  attention back to profiling the caller.
