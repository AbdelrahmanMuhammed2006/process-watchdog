# Process Watchdog Viva Study Guide

## Source and test files

| File | Responsibility |
|---|---|
| `src/main.c` | Parses CLI or configuration selection, initializes the watchdog, runs it, and cleans up. |
| `src/config.c` | Trims key/value lines, ignores comments/malformed entries, parses bounded integers, copies strings safely, and applies defaults. |
| `src/config.h` | Defines `WatchdogConfig` and the default/load interfaces. |
| `src/process.c` | Quotes the executable for `CreateProcessA`, retains process/thread handles, waits for exit, requests graceful shutdown, and force-terminates only after timeout. |
| `src/process.h` | Defines `ManagedProcess` and lifecycle API declarations. |
| `src/backoff.c` | Generates decorrelated-jitter retry delays and maintains breaker transitions with a small xorshift PRNG. |
| `src/backoff.h` | Defines retry state and CLOSED/OPEN/HALF_OPEN breaker state. |
| `src/resource_monitor.c` | Samples process CPU/memory, computes EWMA and rolling CPU Z-score, and detects sustained monotonic memory growth. |
| `src/resource_monitor.h` | Defines sample storage, metrics, and anomaly flag bits. |
| `src/watchdog.c` | Runs the supervisor loop, counts crashes, applies retries/breaker policy, updates telemetry, handles health checks and pipe commands, and cleans up. |
| `src/watchdog.h` | Aggregates watchdog configuration, child, backoff, monitor, status, pipe, and control state. |
| `src/pipe_server.c` | Creates the named pipe and performs bounded overlapped command reads and binary status writes. |
| `src/pipe_server.h` | Defines the pipe name, buffer size, and shared `WatchdogStatus` payload. |
| `src/health.c` | Performs a nonblocking IPv4 TCP connect with a timeout and verifies the socket's final `SO_ERROR`. |
| `src/health.h` | Declares the TCP health-check function. |
| `src/logger.c` | Serializes timestamped log writes using a Win32 critical section. |
| `src/logger.h` | Defines log levels and logger interface. |
| `src/gui/gui_main.c` | GUI entry point; creates the window and runs its message loop. |
| `src/gui/gui_window.c` | Creates controls, refreshes IPC telemetry, draws dashboard cards/logs, dispatches controls, and releases GDI resources. |
| `src/gui/gui_window.h` | Declares the window functions and control identifiers. |
| `src/gui/gui_pipe.c` | Opens the watchdog pipe, requests the status structure, sends commands, and closes the client handle. |
| `src/gui/gui_pipe.h` | Declares GUI-side pipe functions and imports the shared status type. |
| `tests/test.h` | Minimal assertion macro and suite declarations. |
| `tests/test_runner.c` | Runs each suite and prints a pass line after success. |
| `tests/test_backoff.c` | Verifies jitter range/variation, cap, reset, and breaker transitions. |
| `tests/test_config.c` | Exercises whitespace/comments, malformed lines/values, defaults, bounds, and missing-file behavior. |
| `tests/test_resource_monitor.c` | Exercises EWMA, CPU Z-score, static thresholds, and monotonic memory slope using synthetic samples. |
| `tests/test_integration.c` | Starts the watchdog with the dummy executable, queries the named-pipe status, and verifies restart completion. |
| `tests/dummy_target.c` | Deterministic exit/sleep child, visible test window, and gradual memory leak target. |

## Algorithms and invariants

### Retry and breaker

Let `b` be the positive base delay, `m` the configured cap, and `p` the previous delay. The next delay is sampled uniformly from `b` through `min(m, 3p)`. Thus, retries are decorrelated rather than a fixed synchronized exponential series, while never exceeding `m`. `backoff_reset` restores the base delay and zero attempts.

The breaker increments consecutive failures in CLOSED. At five failures it enters OPEN and records a monotonic open timestamp. It rejects launches during a five-second cooldown, then transitions to HALF_OPEN and grants one probe. Probe failure reopens it; a stable process (30 seconds) or explicit success closes it and resets failures.

### Resource monitor

CPU percentage is `100 × Δ(process kernel + user time) / Δ(monotonic wall time)`, with Windows process-time units and wall time converted to the same 100-nanosecond scale. The EWMA is `Eₜ = 0.3Xₜ + 0.7Eₜ₋₁`. The rolling Z-score compares the current sample to up to eight prior samples; at least four are required. If the baseline variance is effectively zero, a strictly higher current sample is flagged. The threshold is strictly greater than 2.5.

For memory, the monitor keeps eight working-set observations and their monotonic timestamps. After five points, it checks that values are nondecreasing and calculates least-squares MB/min slope. A slope of at least 1 MB/min sets the RAM-growth bit. These anomaly bits do not themselves kill the child; static CPU/RAM thresholds and the two statistical indicators are reported to pipe and GUI telemetry.

## Win32 and system-library calls

| Call(s) | Use |
|---|---|
| `CreateProcessA` | Starts the supervised process and the integration-test watchdog process. |
| `WaitForSingleObject` | Polls/awaits child, pipe I/O, and integration-test process completion. `WAIT_TIMEOUT` means the process is still alive. |
| `GetExitCodeProcess` | Reads the final child/test-process exit code after a signaled wait. |
| `TerminateProcess` | Last-resort child shutdown after graceful signaling times out; also bounds failed integration tests. |
| `CloseHandle` | Releases process, thread, event, pipe-client, and pipe-server handles. |
| `EnumWindows`, `GetWindowThreadProcessId`, `PostMessageA` | Finds top-level windows owned by the child and posts `WM_CLOSE`. |
| `GenerateConsoleCtrlEvent` | Sends `CTRL_BREAK_EVENT` to the child process group before forced termination. |
| `SetConsoleCtrlHandler` | Converts console close/Ctrl events into a supervisor stop request. |
| `GetTickCount`, `GetTickCount64`, `Sleep` | Seed jitter, time retry cooldowns and monitor samples monotonically, and wait between retries. |
| `GetProcessTimes` | Reads child kernel/user CPU counters. |
| `GetProcessMemoryInfo` (PSAPI) | Reads working-set size; linked using `-lpsapi`. |
| `CreateNamedPipeA`, `ConnectNamedPipe`, `DisconnectNamedPipe` | Creates and accepts connections on the control/status endpoint. |
| `CreateEventA`, `CancelIoEx`, `GetOverlappedResult` | Tracks overlapped pipe operations and cancels/drains timed-out work before closing events. |
| `ReadFile`, `WriteFile` | Transfers pipe commands and the fixed `WatchdogStatus` payload. |
| `GetLastError` | Distinguishes pending, timeout, broken-pipe, and connection outcomes. |
| `GetLocalTime` | Formats human-readable log/status timestamps; it is not used for elapsed-time decisions. |
| `InitializeCriticalSection`, `EnterCriticalSection`, `LeaveCriticalSection`, `DeleteCriticalSection` | Serializes logger access and releases its synchronization primitive. |
| `WSAStartup`, `WSACleanup` | Initializes/releases Winsock for each bounded TCP health check. |
| `socket`, `ioctlsocket`, `connect`, `select`, `getsockopt`, `closesocket` | Creates a nonblocking TCP socket, waits up to the configured interval, and checks final connect status. |
| `inet_addr`, `gethostbyname`, `htons` | Converts the IPv4 host/port used by the health check. |
| `CreateFileA`, `WaitNamedPipeA`, `SetNamedPipeHandleState` | GUI opens the named pipe, waits for a busy server, and selects message mode. |
| `GetModuleFileNameA` | Locates the GUI executable directory so it can start the adjacent watchdog binary. |
| `GetTempPathA`, `GetTempFileNameA`, `DeleteFileA` | Creates and removes unique temporary files in config tests. |
| `GetFullPathNameA` | Resolves integration-test paths to the built executables. |
| `RegisterClassExA`, `CreateWindowExA`, `CreateWindowA`, `LoadCursor`, `LoadIcon` | Registers and constructs the dashboard window and controls. |
| `ShowWindow`, `UpdateWindow`, `GetMessageA`, `TranslateMessage`, `DispatchMessageA`, `DefWindowProcA`, `PostQuitMessage` | Displays the GUI and drives its standard Win32 message loop. |
| `SetTimer`, `KillTimer`, `InvalidateRect`, `SendMessageA`, `GetWindowTextA`, `SetWindowTextA`, `GetWindow`, `GetNextWindow` | Refreshes telemetry and manages input/control/list-box state. |
| `GetClientRect`, `BeginPaint`, `EndPaint`, `FillRect`, `SetBkMode`, `SetTextColor`, `TextOutA`, `DrawTextA`, `SelectObject`, `CreatePen`, `CreateSolidBrush`, `RoundRect`, `DeleteObject` | Paints dashboard cards and releases GDI objects. |
| `MessageBoxA` | Presents GUI launch/input errors. |

## Build and verification status

Use `build.bat all` or `make all`; `build.bat core`, `gui`, `tests`, and `clean` select individual targets. The batch wrapper uses `make` if available, otherwise compiles the target directly with `gcc`. Tests run through `build.bat tests` or `make tests`.

## GUI user manual and live demo

### Inputs and buttons

- **Command:** target executable path. **Browse...** opens an `.exe` picker.
- **Arguments:** command-line arguments passed to the target.
- **Max Retries:** maximum supervisor launch/restart attempts.
- **Delay (ms):** initial retry delay; later retries use capped decorrelated jitter.
- **Start:** creates a hidden watchdog supervisor inside the GUI's kill-on-close Job Object.
- **Stop:** sends the supervisor a graceful STOP request; the watchdog shuts down its child.
- **Restart:** requests a child restart while keeping the supervisor alive.
- **[!] Crash Demo:** launches `cmd.exe /c exit 1` repeatedly to show retry behavior.
- **[OK] Clean Exit:** launches `cmd.exe /c exit 0` to demonstrate the no-restart normal-exit path.
- **[CB] Breaker Demo:** launches a repeatedly failing command with short retry delays.
- **[?] Help:** displays built-in usage and telemetry descriptions.
- **[X] Clear Logs:** truncates the supervisor's active log file through the named-pipe control protocol and clears the GUI log list.
- **Always Restart (even Exit 0):** opts into restarting a child that exits successfully; **[APP] Window Demo** demonstrates this by relaunching the window after it is closed.
- Closing the dashboard closes its Job Object. Windows then terminates all assigned supervisors and their descendants, avoiding orphaned processes.

### Telemetry and walkthrough

The supervisor card reports STANDBY/RUNNING/STOPPED/CRASHED. The breaker badge is green for CLOSED, amber for HALF_OPEN (one probe after cooldown), and red for OPEN (retries paused). CPU reports the current percentage, EWMA `0.3 × current + 0.7 × prior`, and rolling Z-score; Z > 2.5 is a red spike alert. RAM reports working-set MB and the rolling memory slope. Static CPU/RAM threshold violations, CPU spikes, and sustained RAM growth appear in the red anomaly line. The log list updates only when its IPC tail changes and scrolls to the newest entry.

To demonstrate: use **[OK] Clean Exit** and observe FINISHED with a zero exit; run **[!] Crash Demo** and observe restart increments; try **[CB] Breaker Demo** to trigger recovery-state changes; use **[APP] Window Demo**, close its window, and observe the clean-exit restart; use **Browse...** and **Start** to monitor a real long-running executable; check CPU/RAM metrics, use **[X] Clear Logs**, then **Stop**. Closing the GUI demonstrates kill-on-job-close cleanup. The GUI resolves its companion executables beside itself, replays the supervisor's recent log ring on connect, and keeps the last snapshot/history through disconnects.

## 15 viva questions and answers

1. **Why separate `process.c` from `watchdog.c`?** Process creation, waiting, handle ownership, and termination form a lifecycle API; the watchdog can focus on policy and recovery.
2. **Why pass a mutable command-line buffer to `CreateProcessA`?** Windows may modify the command-line buffer. The implementation builds a bounded mutable array and quotes the executable so paths with spaces are parsed correctly.
3. **Why use a new process group?** It provides a process-group identifier for a targeted `CTRL_BREAK_EVENT` during graceful console shutdown.
4. **Why is `TerminateProcess` a fallback?** It immediately ends a process without normal cleanup, so the supervisor first gives windows/console handlers time to exit.
5. **How does decorrelated jitter differ from deterministic exponential backoff?** Each delay is randomized relative to the prior delay, reducing synchronized retries while respecting a configured cap.
6. **What does each circuit-breaker state mean?** CLOSED allows launch attempts, OPEN rejects them until cooldown, and HALF_OPEN permits only one recovery probe.
7. **When does the breaker reset?** A 30-second stable child run is treated as recovery and clears failure count and backoff history.
8. **What is the EWMA equation used here?** `Eₜ = 0.3Xₜ + 0.7Eₜ₋₁`; recent CPU samples receive more weight while prior history remains influential.
9. **How is a CPU Z-score calculated?** Subtract the rolling baseline mean from the current sample and divide by baseline standard deviation; flag values above 2.5 after four baseline points.
10. **How is memory growth distinguished from a high working set?** A static threshold flags size; leak suspicion requires five monotonic samples and a least-squares slope of at least 1 MB/min.
11. **Why use `GetTickCount64` rather than local time for elapsed intervals?** It is monotonic and does not jump when wall-clock time is adjusted.
12. **What is the role of the named pipe?** It lets the GUI request a status structure or send STOP/RESTART without sharing process memory.
13. **Why use overlapped pipe I/O?** It bounds connection/read/write waits and lets the supervisor continue its control loop rather than blocking indefinitely.
14. **How does config parsing fail safely?** It starts from defaults, trims whitespace, ignores comments and malformed values, bounds numeric settings, and rejects oversized lines.
15. **What does the test suite establish, and what remains unknown?** It covers unit algorithms/configuration and a process/pipe integration path; runtime results require executing the suite on Windows with the MinGW toolchain.
