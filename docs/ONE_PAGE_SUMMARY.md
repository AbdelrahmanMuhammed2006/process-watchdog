# Process Watchdog — One-Page Summary

**Purpose.** Supervise a Windows child process, restart it after failures, expose status/control over a named pipe, and surface resource anomalies in a Win32 dashboard.

**Architecture.** `main.c` loads CLI/configuration values and initializes `watchdog.c`. The watchdog owns `process.c`, `backoff.c`, `resource_monitor.c`, `health.c`, `logger.c`, and the `pipe_server.c` endpoint. The GUI is a separate process that reads `WatchdogStatus` and sends STOP/RESTART messages over `\\.\pipe\WatchdogControlPipe`.

**Process lifecycle.** `CreateProcessA` starts a new process group. On shutdown the supervisor posts `WM_CLOSE` to windows owned by the child, emits `CTRL_BREAK_EVENT`, waits 1.5 seconds, and falls back to `TerminateProcess`; process and thread handles are closed after exit.

**Recovery algorithms.**

- **Decorrelated jitter:** sample each retry delay uniformly from `[base, min(max, 3 × previous)]`; cap prevents unbounded waits and jitter avoids synchronized restart storms.
- **Circuit breaker:** CLOSED permits normal retries; five consecutive failures transition to OPEN for five seconds; after cooldown one HALF_OPEN probe is allowed. A 30-second stable run resets the breaker and delay history.
- **CPU:** compute process CPU percentage against `GetTickCount64` monotonic elapsed time. EWMA uses `0.3 × sample + 0.7 × prior EWMA`. A rolling Z-score uses up to eight prior samples and flags `Z > 2.5` after at least four baseline observations.
- **Memory:** an eight-sample linear regression flags monotonic working-set growth of at least `1 MB/min` after five observations. Configured CPU and RAM thresholds are separate anomaly bits.

**Win32 surface.** Process APIs (`CreateProcessA`, wait/exit-code APIs, `TerminateProcess`), synchronization and overlapped I/O (events, `ConnectNamedPipe`, `ReadFile`, `WriteFile`), process telemetry (`GetProcessTimes`, PSAPI `GetProcessMemoryInfo`), console/window shutdown, Winsock health checks, and GDI/User32 dashboard calls.

**Build and verification.** `build.bat` / Make targets: `all`, `core`, `gui`, `tests`, `clean`. Binaries go to `build/`; core/tests link PSAPI. Tests cover delay/jitter/cap/reset/breaker transitions, config trimming/comments/malformed values/defaults/clamps, synthetic EWMA/Z-score/memory slope/thresholds, and watchdog restart plus pipe status. **Execution status:** GCC/Clang/MSVC and GNU Make were not present in the inspected environment, so test compilation and runtime verification remain unperformed.
