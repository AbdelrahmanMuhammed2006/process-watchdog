# PROCESS WATCHDOG & AUTONOMOUS RESOURCE MONITOR

**Pure C99 & Win32 Kernel-Level Process Supervision, Self-Healing Resilience & Real-Time GDI Telemetry**

**Course:** System Programming · **Language:** Pure C99 · **OS:** Windows (Win32 API) · **Runtime:** zero external runtime dependencies
**Repository:** [github.com/AbdelrahmanMuhammed2006/process-watchdog](https://github.com/AbdelrahmanMuhammed2006/process-watchdog)
**Team/student IDs:** Not supplied; add only verified roster information. The printable HTML/PDF includes an inline SVG QR for the repository URL.

## Overview

The headless `watchdog.exe` launches, monitors, and recovers a target process, while a Win32 Job Object owns and cleans up its process tree.
It samples CPU and working-set memory, detects anomalies, and applies capped, jittered restart behavior with a three-state circuit breaker.
Status and control records travel through `\\.\pipe\WatchdogControlPipe` to the separate, double-buffered `watchdog-gui.exe` dashboard.

```text
Target Child  <->  Win32 Job  <->  Supervisor  <== Named Pipe ==>  GDI Dashboard
```

## Engineering breakdown

| Windows internals | Purpose |
|---|---|
| **Process lifecycle:** `CreateProcessA(CREATE_SUSPENDED)`, `WaitForSingleObject`, `GetExitCodeProcess`, `TerminateProcess`, `SetConsoleCtrlHandler` | Create the child suspended, assign it to its Job before resuming, observe exit, decode status, and request graceful supervisor shutdown before fallback termination. |
| **Job Objects:** `CreateJobObjectA`, `SetInformationJobObject(JobObjectExtendedLimitInformation)`, `QueryInformationJobObject` | `JOB_OBJECT_LIMIT_KILL_ON_JOB_CLOSE` cleans up the owned tree; optional `JOB_OBJECT_LIMIT_PROCESS_MEMORY` and `JOB_OBJECT_LIMIT_ACTIVE_PROCESS` enforce configured quotas; query peak job memory. |
| **IPC and telemetry:** `CreateNamedPipeA`, `ConnectNamedPipe`, `GetProcessTimes`, `GetProcessMemoryInfo` | Serve local status/control and derive CPU time and working-set samples. `PeekNamedPipe` and `SendMessageTimeoutA` are relevant Win32 reference APIs, but are **not called by this build**. |
| **GDI and docking:** `CreateCompatibleDC`, `BitBlt`, 60-sample `MoveToEx`/`LineTo`, `SPI_GETWORKAREA`, `FindWindowA` | Double-buffer the dashboard, draw CPU/EWMA/RAM sparklines, position the dashboard in the work area, and dock the demo window. |

## Resilience, telemetry, and recovery

1. **EWMA + rolling Welford Z-score.** `Eₜ = 0.3Xₜ + 0.7Eₜ₋₁`. The current rolling CPU window computes its population mean and sum of squared deviations using Welford's recurrence; `z = (X−μ)/σ`, with an anomaly when `z > 2.5`. Existing static CPU/RAM limits remain active.
2. **Memory-growth detection.** Least-squares working-set slope in MB/min; flag only monotonic growth at ≥1 MB/min after at least five samples.
3. **Circuit breaker + jitter.** CLOSED opens after five consecutive failures, waits five seconds, then admits one HALF_OPEN probe. Decorrelated jitter samples `[base, min(cap, 3 × previous)]`; success/stability resets retry state.
4. **Job Object containment.** Child creation is suspended until Job assignment and limits are configured. Closing the Job cleans the process tree; optional memory and active-process quotas bound use. This is process containment, not a security sandbox.
5. **Exit labels and timing.** `0 CLEAN_EXIT` · `1 APP_CRASH` · `0xC0000005 ACCESS_VIOLATION` · `0xC00000FD STACK_OVERFLOW`. These are explicit labels, not a complete NTSTATUS decoder. The UI's “MTTR” field reports monotonic child lifetime to observed exit; it is **not** service-restoration time or a performance benchmark.

## Build, demos, and evidence

```sh
make clean && make all && make tests
```

On Windows, `verify_setup.bat` checks GCC, builds the targets, and runs tests. Build flags include `-std=c99 -Wall -Wextra`; core/tests link `-lpsapi -lws2_32 -lm`, while the GUI adds `-lgdi32 -luser32 -lcomctl32 -lcomdlg32`.

**Functional suites:** backoff · config · resource monitor · integration.
**Observed run:** the requested MSYS2 build/test command completed successfully with zero compiler warnings; all four suites passed.
**Demos:** [1] Crash Loop · [2] Clean Exit · [3] Circuit Breaker · [4] Memory Leak · [5] Docked Window App.
**Measurement note:** no controlled performance benchmarks are claimed.
