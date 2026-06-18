<!-- Windows port. Derived from intel/intel-performance-skills (MIT). Original (C) 2026 Intel Corporation. -->
# mutex-to-rwlock benchmark results

## Status

The table below is the **upstream Linux reference measurement**, not a Windows
measurement. Keep it only as a shape-of-results sanity check: exclusive mutexes
plateau under read-heavy contention, while reader/writer locks scale until their
reader-count bookkeeping becomes the next bottleneck.

TODO: rerun `run-mutex-to-rwlock-bench.ps1` on a Windows machine with clang-cl
and record the machine, Windows build, compiler version, CPU topology, and
profiler used (VTune, AMD uProf, or WPR/WPA).

## Upstream Linux Reference

Machine: 2-socket, 40 cores/socket, 2 threads/core (160 logical CPUs)  
Kernel: Linux 7.0.0-rc5+  
Test config: pinned to socket 0 physical cores, max 32 threads  
Barrier sync: all threads started simultaneously

### Throughput scaling, 0% writes

```text
threads   mutex (Mops/s)  rwlock (Mops/s)     speedup
------  ---------------  ---------------  ----------
     1             1.64             1.64        1.0x
     2             1.29             3.23        2.5x
     4             0.97             6.45        6.6x
     8             1.09            12.59       11.6x
    16             1.08            18.20       16.8x
    32             1.06            15.47       14.6x
```

Reference claim: mutex throughput degrades from 1.64 to 1.06 Mops/s due to
serialization; rwlock scales to 16.8x at 16 cores, then flattens as reader-count
atomic contention becomes visible.

### Throughput with writes

```text
write_pct=1%:
threads   mutex (Mops/s)  rwlock (Mops/s)     speedup
     1             1.64             1.64        1.0x
     2             1.29             2.91        2.3x
     4             0.97             2.81        2.9x
     8             1.09             2.76        2.5x
    16             1.02             2.71        2.6x
    32             1.01             2.70        2.7x

write_pct=5%:
threads   mutex (Mops/s)  rwlock (Mops/s)     speedup
     1             1.71             1.71        1.0x
     2             1.35             2.07        1.5x
     4             1.01             1.79        1.8x
     8             1.12             1.77        1.6x
    16             1.05             1.74        1.7x
    32             1.03             1.73        1.7x
```

Reference claim: even 1-5% writes cap reader/writer scaling because a writer
must wait for all readers to release, and all readers wait while the writer is
active.

## Windows Results

TODO: measure on Windows. Do not copy the Linux numbers into this section.

Recommended fields:

```text
Machine:
Windows build:
Compiler:
Profiler:
Command:
threads   mutex (Mops/s)  rwlock (Mops/s)     speedup
```
