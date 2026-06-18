<!-- Windows port. Derived from intel/intel-performance-skills (MIT). Original (C) 2026 Intel Corporation. -->
# Library version reference (Windows)

This file is loaded by `patterns/library-version-upgrade.md` when a hot symbol
from a DLL has been identified in profiling output.

This Windows port intentionally does **not** copy the upstream Linux `.so` table.
Only include rows whose Windows deployment/version advice is backed by a primary
source. If a library looks promising but the version-performance relationship is
not verified, keep it in the TODO section.

---

## Verified Windows rows

| Hot module / symbols | Library | Recommended state | Why this row is safe |
|---|---|---|---|
| `ucrtbase.dll`: `memcpy`, `memmove`, `memset`, `strlen`, `strcmp`, allocation helpers | Universal C Runtime (UCRT) | Prefer the centrally serviced Windows UCRT. If app-local deployment is required, use the UCRT files from the current Windows SDK redist and test against the system copy. | Microsoft documents app-local UCRT deployment as supported but not recommended for performance and security reasons. |
| `vcruntime140.dll`, `vcruntime140_1.dll`, `msvcp140.dll`, `concrt140.dll`: C++ runtime / STL frames | Microsoft Visual C++ Redistributable | Prefer central deployment of the latest supported Visual C++ Redistributable that matches the toolset family used by the app. | Microsoft says the latest supported redistributable contains the most recent C++ features plus security, reliability, and performance improvements, and recommends central deployment for servicing. |

These rows are deployment checks, not guaranteed micro-benchmark wins. If the DLL
is already centrally serviced and current, the bottleneck is probably not a
library-version gap.

---

## TODO candidates - do not present as verified

| Candidate DLL / symbols | What to verify before promoting |
|---|---|
| `libcrypto-3-x64.dll`, `libcrypto-3.dll`: AES-GCM, AES-XTS, SHA, BN symbols | Check the exact OpenSSL release notes / changelog for the target version and architecture. OpenSSL release notes document performance and assembler work across releases, but this port has not verified a Windows x86-64 symbol-to-minimum-version table. |
| `zlib1.dll`, `zlib-ng*.dll`: `deflate`, `inflate`, `crc32`, Adler/CRC helpers | Verify whether the application ships classic zlib or zlib-ng, the exact release, and whether the relevant Windows build enables x86 intrinsics. Do not recommend replacing zlib with zlib-ng without compatibility and benchmark validation. |
| `libpng*.dll`, `libjpeg*.dll`, `jpeg*.dll`, image-codec DLLs | Verify the vendored project, release notes, CPU-dispatch settings, and ABI compatibility. Codec performance often depends more on build options than the filename alone. |

---

## Version detection primitives

### Loaded modules for a running process

```powershell
Get-Process -Id <pid> |
  Select-Object -ExpandProperty Modules |
  Select-Object ModuleName, FileName,
    @{Name="FileVersion"; Expression={$_.FileVersionInfo.FileVersion}},
    @{Name="ProductVersion"; Expression={$_.FileVersionInfo.ProductVersion}}
```

### File version for a known DLL path

```powershell
(Get-Item -LiteralPath "C:\path\to\module.dll").VersionInfo |
  Select-Object FileVersion, ProductVersion, CompanyName, FileDescription
```

### Binary imports

Run from a Developer Command Prompt or a shell where Visual Studio tools are on
`PATH`:

```powershell
dumpbin /DEPENDENTS app.exe
```

### OpenSSL

If the application exposes the OpenSSL command-line tool:

```powershell
openssl version -a
```

Otherwise inspect the loaded `libcrypto*.dll` file version and compare it with
the OpenSSL release notes before making any recommendation.

---

## Sources for verified rows

- Microsoft Learn: Universal CRT deployment, which notes that local deployment
  is supported but not recommended for performance and security reasons:
  <https://learn.microsoft.com/en-us/cpp/windows/universal-crt-deployment>
- Microsoft Learn: Latest supported Visual C++ Redistributable, which states the
  latest supported version contains security, reliability, and performance
  improvements:
  <https://learn.microsoft.com/en-us/cpp/windows/latest-supported-vc-redist>
- Microsoft Learn: Choosing a deployment method, which recommends central
  deployment of the Visual C++ Redistributable:
  <https://learn.microsoft.com/en-us/cpp/windows/choosing-a-deployment-method>
- OpenSSL 3.3 release notes, used only as a reminder to verify third-party
  release notes before promoting TODO candidates:
  <https://openssl-library.org/news/openssl-3.3-notes/>
