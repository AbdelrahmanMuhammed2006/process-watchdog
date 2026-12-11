# Process Watchdog — One-Page Summary

**Purpose.** Supervise a Windows child process, restart it after failures, expose status/control over a named pipe, and surface resource anomalies in a Win32 dashboard.

**Architecture.** `main.c` loads CLI/configuration values and initializes `watchdog.c`. The watchdog owns `process.c`, `backoff.c`, `resource_monitor.c`, `health.c`, `logger.c`, and the `pipe_server.c` endpoint. The GUI is a separate process that reads `WatchdogStatus` and sends STOP/RESTART messages over `\\.\pipe\WatchdogControlPipe`.

**Process lifecycle and sandbox.** `CreateProcessA` starts a suspended child which is assigned to a Win32 Job Object before it resumes. `JOB_OBJECT_LIMIT_KILL_ON_JOB_CLOSE` cleans up the process tree; optional `JOB_OBJECT_LIMIT_PROCESS_MEMORY` (using `max_memory_mb`) and `JOB_OBJECT_LIMIT_ACTIVE_PROCESS` limits bound memory and process fan-out. Peak job memory is captured before closing the job. Shutdown posts `WM_CLOSE`, emits `CTRL_BREAK_EVENT`, waits 1.5 seconds, then falls back to `TerminateProcess`.

**Recovery algorithms.**

- **Decorrelated jitter:** sample each retry delay uniformly from `[base, min(max, 3 × previous)]`; cap prevents unbounded waits and jitter avoids synchronized restart storms.
- **Circuit breaker:** CLOSED permits normal retries; five consecutive failures transition to OPEN for five seconds; after cooldown one HALF_OPEN probe is allowed. A 30-second stable run resets the breaker and delay history.
- **CPU:** compute process CPU percentage against `GetTickCount64` monotonic elapsed time. EWMA uses `0.3 × sample + 0.7 × prior EWMA`. A rolling Z-score uses up to eight prior samples and flags `Z > 2.5` after at least four baseline observations.
- **Memory:** an eight-sample linear regression flags monotonic working-set growth of at least `1 MB/min` after five observations. Configured CPU and RAM thresholds are separate anomaly bits.
- **Exit diagnosis:** logged exit codes decode `0` as `CLEAN_EXIT`, `1` as `APP_CRASH`, `0xC0000005` as `ACCESS_VIOLATION`, and `0xC00000FD` as `STACK_OVERFLOW`.

**Dashboard and demos.** The GUI docks at the work-area origin and keeps five numbered live demos: **[1] Crash Loop**, **[2] Clean Exit**, **[3] Circuit Breaker**, **[4] Memory Leak**, **[5] Window App**. It plots 60-sample CPU/EWMA and RAM sparklines with GDI, shows MTTR/peak job memory, decodes exit codes, and exports `watchdog_report.txt`.

**Win32 surface.** Process and Job Object APIs (`CreateProcessA`, `CreateJobObjectA`, `SetInformationJobObject`, `AssignProcessToJobObject`, `QueryInformationJobObject`, wait/exit-code APIs, `TerminateProcess`), named-pipe overlapped I/O, PSAPI process telemetry, console/window shutdown, Winsock health checks, and GDI/User32 dashboard calls.

**Build and verification.** `build.bat` / Make targets: `all`, `core`, `gui`, `tests`, `clean`. The batch wrapper prefers GNU Make and falls back to direct GCC builds. Binaries go to `build/`; core/tests link PSAPI. Tests cover delay/jitter/cap/reset/breaker transitions, config trimming/comments/malformed values/defaults/clamps, synthetic EWMA/Z-score/memory slope/thresholds, and watchdog restart plus pipe status.
