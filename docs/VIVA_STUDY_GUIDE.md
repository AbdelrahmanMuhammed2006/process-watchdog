# Win32 Process Watchdog & Autonomous Resource Monitor — Viva Study Guide

**Course:** System Programming · **Repository:** https://github.com/AbdelrahmanMuhammed2006/process-watchdog · **Team/IDs:** fill only from verified course roster.


## Source and test files

| File | Responsibility |
|---|---|
| `src/main.c` | Parses CLI or configuration selection, initializes the watchdog, runs it, and cleans up. |
| `src/config.c` | Trims key/value lines, ignores comments/malformed entries, parses bounded integers, and loads optional Job Object memory/process limits. |
| `src/config.h` | Defines `WatchdogConfig` and the default/load interfaces. |
| `src/process.c` | Quotes the executable, starts it suspended, assigns a kill-on-close Job Object and optional memory/active-process limits before resume, captures peak job memory, and performs graceful-then-forced shutdown. |
| `src/process.h` | Defines `ManagedProcess` and lifecycle API declarations. |
| `src/backoff.c` | Generates decorrelated-jitter retry delays and maintains breaker transitions with a small xorshift PRNG. |
| `src/backoff.h` | Defines retry state and CLOSED/OPEN/HALF_OPEN breaker state. |
| `src/resource_monitor.c` | Samples process CPU/memory, computes EWMA and rolling CPU Z-score, and detects sustained monotonic memory growth. |
| `src/resource_monitor.h` | Defines sample storage, metrics, and anomaly flag bits. |
| `src/watchdog.c` | Runs retries/breaker policy, logs decoded exit codes, MTTR and peak job memory, updates telemetry, and handles pipe commands and cleanup. |
| `src/watchdog.h` | Aggregates watchdog configuration, child, backoff, monitor, status, pipe, and control state. |
| `src/pipe_server.c` | Creates the named pipe and performs bounded overlapped command reads and binary status writes. |
| `src/pipe_server.h` | Defines the pipe name, buffer size, and shared `WatchdogStatus` payload. |
| `src/health.c` | Performs a nonblocking IPv4 TCP connect with a timeout and verifies the socket's final `SO_ERROR`. |
| `src/health.h` | Declares the TCP health-check function. |
| `src/logger.c` | Serializes timestamped log writes using a Win32 critical section. |
| `src/logger.h` | Defines log levels and logger interface. |
| `src/gui/gui_main.c` | GUI entry point; creates the window and runs its message loop. |
| `src/gui/gui_window.c` | Docks the dashboard, tracks its supervisor job, drives five numbered presets, draws 60-sample GDI sparklines and cards, exports reports, and releases GUI resources. |
| `src/gui/gui_window.h` | Declares the window functions and control identifiers. |
| `src/gui/gui_pipe.c` | Opens the watchdog pipe, requests the status structure, sends commands, and closes the client handle. |
| `src/gui/gui_pipe.h` | Declares GUI-side pipe functions and imports the shared status type. |
| `tests/test.h` | Minimal assertion macro and suite declarations. |
| `tests/test_runner.c` | Runs each suite and prints a pass line after success. |
| `tests/test_backoff.c` | Verifies jitter range/variation, cap, reset, and breaker transitions. |
| `tests/test_config.c` | Exercises whitespace/comments, malformed lines/values, defaults, bounds, and missing-file behavior. |
| `tests/test_resource_monitor.c` | Exercises EWMA, CPU Z-score, static thresholds, and monotonic memory slope using synthetic samples. |
| `tests/test_integration.c` | Starts the watchdog with the dummy executable, validates pipe replay, Job Object peak memory, crash decoding, and clean-exit restart policy. |
| `tests/dummy_target.c` | Deterministic exit/sleep child, docked visible app with crash button, and gradual memory leak target. |

### Current line-level source landmarks

| File | Line | Anchor / reading focus |
|---|---:|---|
| `src/main.c` | L17 | CLI entry / init-run-cleanup |
| `src/config.c` | L9 | trimming; config_load validates bounded values |
| `src/config.h` | L4 | WatchdogConfig shared settings |
| `src/process.c` | L66 | suspended child and Job Object assignment |
| `src/process.h` | L7 | ManagedProcess handle ownership |
| `src/backoff.c` | L31 | decorrelated jitter |
| `src/backoff.h` | L7 | breaker states / BackoffState |
| `src/resource_monitor.c` | L110 | PSAPI and CPU sampling |
| `src/resource_monitor.h` | L13 | sample window and metrics types |
| `src/watchdog.c` | L247 | supervisor state machine |
| `src/watchdog.h` | L12 | aggregated Watchdog state |
| `src/health.c` | L9 | nonblocking TCP check |
| `src/health.h` | L4 | health-check interface |
| `src/logger.c` | L56 | serialized file and replay logging |
| `src/logger.h` | L6 | log levels / logger API |
| `src/pipe_server.c` | L49 | pipe status replay snapshot |
| `src/pipe_server.h` | L12 | WatchdogStatus contract |
| `src/gui/gui_main.c` | L6 | GUI entry and message loop |
| `src/gui/gui_window.c` | L682 | WM_COMMAND / WM_TIMER / WM_PAINT |
| `src/gui/gui_window.h` | L8 | control identifiers |
| `src/gui/gui_pipe.c` | L54 | pipe status client |
| `src/gui/gui_pipe.h` | L9 | GUI IPC declarations |
| `tests/test.h` | L6 | test assertion macro |
| `tests/test_runner.c` | L3 | test suite dispatcher |
| `tests/test_backoff.c` | L4 | retry and breaker tests |
| `tests/test_config.c` | L7 | configuration parser tests |
| `tests/test_integration.c` | L35 | process and pipe integration |
| `tests/test_resource_monitor.c` | L4 | synthetic resource tests |
| `tests/dummy_target.c` | L132 | reproducible child and GUI demo |

## Algorithms and invariants

### Retry and breaker

Let `b` be the positive base delay, `m` the configured cap, and `p` the previous delay. The next delay is sampled uniformly from `b` through `min(m, 3p)`. Thus, retries are decorrelated rather than a fixed synchronized exponential series, while never exceeding `m`. `backoff_reset` restores the base delay and zero attempts.

The breaker increments consecutive failures in CLOSED. At five failures it enters OPEN and records a monotonic open timestamp. It rejects launches during a five-second cooldown, then transitions to HALF_OPEN and grants one probe. Probe failure reopens it; a stable process (30 seconds) or explicit success closes it and resets failures. Retry delay is decorrelated jitter sampled from the base through `min(cap, 3 × previous)`; the cap bounds waiting while randomization de-synchronizes repeated failures.

### Resource monitor

CPU percentage is `100 × Δ(process kernel + user time) / Δ(monotonic wall time)`, with Windows process-time units and wall time converted to the same 100-nanosecond scale. The EWMA is `Eₜ = 0.3Xₜ + 0.7Eₜ₋₁`. The rolling Z-score compares the current sample to up to eight prior samples; at least four are required. If the baseline variance is effectively zero, a strictly higher current sample is flagged. The threshold is strictly greater than 2.5.

For memory, the monitor keeps eight working-set observations and their monotonic timestamps. After five points, it checks that values are nondecreasing and calculates least-squares MB/min slope. A slope of at least 1 MB/min sets the RAM-growth bit. These anomaly bits do not themselves kill the child; static CPU/RAM thresholds and the two statistical indicators are reported to pipe and GUI telemetry.

### Job Object sandbox and exit decoding

The child is created suspended so `process.c` can assign it to a Job Object and set `JOB_OBJECT_LIMIT_KILL_ON_JOB_CLOSE` before the target executes. If configured, `JOB_OBJECT_LIMIT_PROCESS_MEMORY` uses `max_memory_mb`; `JOB_OBJECT_LIMIT_ACTIVE_PROCESS` uses `max_active_processes` to bound child process creation. Closing the job after exit captures peak job memory and terminates any remaining members. The logger maps exit status `0` to `CLEAN_EXIT`, `1` to `APP_CRASH`, `0xC0000005` to `ACCESS_VIOLATION`, and `0xC00000FD` to `STACK_OVERFLOW`.

## Win32 and system-library calls

| Call(s) | Use |
|---|---|
| `CreateProcessA` | Starts the supervised process and the integration-test watchdog process. |
| `WaitForSingleObject` | Polls/awaits child, pipe I/O, and integration-test process completion. `WAIT_TIMEOUT` means the process is still alive. |
| `GetExitCodeProcess` | Reads the final child/test-process exit code after a signaled wait. |
| `TerminateProcess` | Last-resort child shutdown after graceful signaling times out; also bounds failed integration tests. |
| `CreateJobObjectA`, `SetInformationJobObject`, `AssignProcessToJobObject` | Creates a scoped kill-on-close child sandbox and applies optional memory and active-process limits before resume. |
| `QueryInformationJobObject`, `TerminateJobObject` | Reads peak job memory and stops only the GUI-owned session job if graceful supervisor shutdown times out. |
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
| `GetModuleFileNameA` | Resolves the test executable's directory for locating sibling integration binaries and the GUI's companion binaries. |
| `RegisterClassExA`, `CreateWindowExA`, `CreateWindowA`, `LoadCursor`, `LoadIcon` | Registers and constructs the dashboard window and controls. |
| `SystemParametersInfoA`, `GetWindowRect`, `SetWindowPos`, `GetSystemMetrics`, `FindWindowA` | Docks the dashboard and demo application relative to the work area and screen bounds. |
| `ShowWindow`, `UpdateWindow`, `GetMessageA`, `TranslateMessage`, `DispatchMessageA`, `DefWindowProcA`, `PostQuitMessage` | Displays the GUI and drives its standard Win32 message loop. |
| `SetTimer`, `KillTimer`, `InvalidateRect`, `SendMessageA`, `GetWindowTextA`, `SetWindowTextA`, `GetWindow`, `GetNextWindow` | Refreshes telemetry and manages input/control/list-box state. |
| `GetClientRect`, `BeginPaint`, `EndPaint`, `FillRect`, `SetBkMode`, `SetTextColor`, `TextOutA`, `DrawTextA`, `SelectObject`, `CreatePen`, `CreateSolidBrush`, `RoundRect`, `MoveToEx`, `LineTo`, `DeleteObject` | Double-buffers dashboard cards, draws CPU/EWMA/RAM sparklines, and releases GDI objects. |
| `MessageBoxA` | Presents GUI launch/input errors. |

## Build and verification status

Use `build.bat all` or `make all`; `build.bat core`, `gui`, `tests`, and `clean` select individual targets. The batch wrapper uses `make` if available, otherwise compiles the target directly with `gcc`. Tests run through `build.bat tests` or `make tests`.

## GUI user manual and live demo

### Inputs and buttons

- **Command:** target executable path. **Browse...** opens an `.exe` picker.
- **Arguments:** command-line arguments passed to the target.
- **Max Retries:** maximum supervisor launch/restart attempts.
- **Delay (ms):** initial retry delay; later retries use capped decorrelated jitter.
- **Start Supervisor:** creates a hidden, tracked supervisor process in a session Job Object.
- **Stop Supervisor:** sends STOP and waits for child cleanup, then terminates only the tracked session job if needed.
- **Restart:** requests a child restart while keeping the supervisor alive.
- **Kill Child (Crash):** terminates the supervised child with exit code 1, triggering restart policy.
- **[1] Crash Loop:** runs `dummy_target.exe --exit-code 1 --sleep 150` with 3 retries and 400 ms delay.
- **[2] Clean Exit:** runs `--exit-code 0 --sleep 200` with Always Restart off.
- **[3] Circuit Breaker:** runs `--exit-code 1 --sleep 50` with 6 retries and 300 ms delay; repeated failures move CLOSED to OPEN.
- **[4] Memory Leak:** allocates 1 MB per second so the working-set slope can raise MEMORY LEAK.
- **[5] Window App:** creates a 360x260 dark window docked to the dashboard with PID, uptime, and Simulate Crash; Always Restart is enabled.
- **[?] Help:** displays built-in usage and telemetry descriptions.
- **[X] Clear Logs:** clears the local log view and replay snapshot in every state. It sends a pipe clear request only while the supervisor is running; FINISHED/STOPPED history does not replay until a new session starts.
- **[S] Save Report:** exports current telemetry and visible logs to `watchdog_report.txt` beside the GUI.
- **Always Restart (even Exit 0):** opts into restarting a child that exits successfully; **[5] Window App** demonstrates this by relaunching the window after it is closed.
- Closing the dashboard closes the tracked supervisor Job Object; the watchdog's child Job Object cleans its process tree without affecting unrelated processes.

### Telemetry and walkthrough

The supervisor card reports STANDBY/RUNNING/STOPPED/FINISHED; the child card shows PID, restart count, MTTR, last exit, and peak job memory. The breaker badge is green for CLOSED, amber for HALF_OPEN (one probe after cooldown), and red for OPEN (retries paused). CPU reports current percentage, EWMA `0.3 × current + 0.7 × prior`, rolling Z-score, and 60-sample CPU/EWMA sparklines; Z > 2.5 is a red spike alert. RAM reports working-set MB, growth slope, and a 60-sample sparkline; sustained growth shows a red MEMORY LEAK badge. Exit values decode CLEAN_EXIT, APP_CRASH, ACCESS_VIOLATION, and STACK_OVERFLOW. Presets stop the previous GUI-owned process job before starting, avoiding name-based termination of unrelated processes.

To demonstrate, run **[1]** to observe APP_CRASH and retries, **[2]** to see a clean stop, **[3]** to watch the breaker open, **[4]** to see the memory anomaly, and **[5]** to close/reopen the docked app. Export with **[S]**, clear with **[X]**, then stop the supervisor or close the dashboard to verify process-tree cleanup.

## 55 model viva questions and answers

1. **What problem does the watchdog solve?**
   It observes a configured Windows child and applies bounded retry policy after failure, with status and logs for diagnosis.

2. **Why separate watchdog policy from process lifecycle?**
   `watchdog.c` decides when to restart; `process.c` owns creation, waiting, handles and termination.

3. **What is a Windows HANDLE?**
   An opaque process-local reference to a kernel object; it must be closed by its owner and is not a PID.

4. **Why is the command line mutable?**
   `CreateProcessA` can modify the supplied command-line buffer; the implementation builds a writable bounded array.

5. **Why quote the executable path?**
   Spaces in a path would otherwise confuse command-line tokenization.

6. **Why start the child suspended?**
   To configure and assign its Job Object before any target code runs.

7. **What does KILL_ON_JOB_CLOSE do?**
   Closing the job handle terminates associated processes; this couples cleanup to job-handle ownership.

8. **Is a Job Object a full security sandbox?**
   No. It groups/limits process behavior but is not equivalent to a restricted token or AppContainer.

9. **What does the process-memory limit do?**
   It asks the Job Object to enforce a configured memory ceiling; exceeding it can terminate a target.

10. **What is the active-process limit for?**
   It bounds the number of job processes and can block child-process creation.

11. **What happens on graceful shutdown?**
   The code posts `WM_CLOSE`, sends `CTRL_BREAK_EVENT`, waits, then falls back to termination.

12. **Why is forced termination a fallback?**
   It does not permit normal cleanup, so the implementation gives cooperative shutdown time first.

13. **What is decorrelated jitter?**
   A randomized retry delay drawn relative to the prior delay, reducing synchronized retry patterns.

14. **What are the jitter bounds?**
   `[base, min(cap, 3 × previous)]`, inclusive in this implementation.

15. **Why cap retry delay?**
   To prevent unbounded time before the next retry.

16. **What does CLOSED mean?**
   Normal launch/retry decisions are allowed while failures are counted.

17. **What does OPEN mean?**
   Launch attempts pause until the configured monotonic cooldown elapses.

18. **What does HALF_OPEN mean?**
   One probe is allowed to test recovery; a failure reopens the circuit.

19. **How does the breaker recover?**
   A successful probe or stable run closes and resets relevant failure/backoff state.

20. **Why use monotonic elapsed time?**
   Wall clock adjustments do not make cooldowns or duration calculations jump backward/forward.

21. **What is a named pipe?**
   A Windows IPC endpoint; this local named pipe carries commands and status between separate processes.

22. **Why overlapped I/O?**
   It allows bounded waits/cancellation rather than indefinitely blocking the supervisor control loop.

23. **What does message mode provide?**
   It preserves message boundaries for pipe reads instead of treating all data as an undifferentiated byte stream.

24. **What is in WatchdogStatus?**
   Child identity/state, restart/exit data, resource metrics, breaker state, MTTR/peak memory and replayed logs.

25. **Why share a C struct over the pipe?**
   The bundled same-build GUI and watchdog use a simple fixed layout; it requires matching definitions and has no general version negotiation.

26. **What is PSAPI used for?**
   `GetProcessMemoryInfo` reads working-set counters.

27. **How is CPU percentage calculated?**
   Delta of child kernel+user CPU time divided by monotonic wall-time delta, times 100.

28. **Why can first CPU reading be zero?**
   There is no prior sample to calculate a delta.

29. **What is EWMA?**
   A weighted average that gives current CPU 0.3 weight and prior EWMA 0.7.

30. **Why smooth CPU?**
   To reduce short-term noise while retaining sensitivity to changing load.

31. **What does a Z-score mean?**
   How many baseline standard deviations the current sample is from the baseline mean.

32. **What Z threshold is used?**
   Strictly greater than 2.5 after enough prior samples (four baseline samples).

33. **What happens if baseline variance is near zero?**
   The implementation flags a strictly higher sample with a sentinel high score rather than divide by near zero.

34. **Is a Z alert a diagnosis?**
   No. It is a statistical anomaly indicator, separate from root-cause analysis.

35. **What memory metric is sampled?**
   Working set, not private bytes or language-level heap allocation.

36. **How is memory growth flagged?**
   After at least five monotonic observations, an eight-sample-window least-squares slope of at least 1 MB/min sets a flag.

37. **Why require monotonic growth?**
   It avoids labeling a fluctuating series as the specific sustained-growth anomaly used here.

38. **Does anomaly telemetry kill the child?**
   No. The monitor reports flags; it does not automatically terminate on these statistical signals.

39. **What is MTTR in this build?**
   `child_mttr_ms` is the recorded monotonic elapsed time from child start to observed exit; interpret its implementation meaning precisely.

40. **Which exit values receive labels?**
   0, 1, 0xC0000005 and 0xC00000FD map to CLEAN_EXIT, APP_CRASH, ACCESS_VIOLATION and STACK_OVERFLOW.

41. **Is that a complete NTSTATUS decoder?**
   No, it is a four-value explicit label table; other values remain hexadecimal.

42. **What does `health.c` test?**
   Bounded TCP reachability via nonblocking connect/select and final socket error check.

43. **Does a successful TCP check prove the app is healthy?**
   No; it only verifies a network connection, not business-level behavior.

44. **Why initialize and clean Winsock?**
   Winsock APIs require startup and the implementation cleans up each check's socket/runtime resources.

45. **What keeps logger writes serialized?**
   A Windows critical section guards file and replay-buffer access.

46. **How many replay lines are retained?**
   Up to 100, represented by the ring buffer in `pipe_server.c`.

47. **How does the GUI refresh?**
   A Win32 timer requests pipe status, synchronizes new log sequences, and invalidates when state changes.

48. **Why double-buffer painting?**
   Render to a memory DC/bitmap then blit once to reduce visible erase/flicker.

49. **Which library draws sparklines?**
   GDI, with `MoveToEx` and `LineTo`, using fixed-size telemetry history in the GUI.

50. **What is the role of `WM_COMMAND`?**
   It dispatches control notifications by `IDC_*` identifier to action handlers.

51. **What does `[4] Memory Leak` actually do?**
   The dummy target allocates and touches 1 MB blocks over time; the monitor can show increasing working set.

52. **What does `[5] Window App` demonstrate?**
   A visible child window docked beside the dashboard; closing/crashing it exercises restart-on-clean-exit configuration and failure handling.

53. **What does integration testing cover?**
   Built processes, pipe status and log history, job telemetry, decoded failures and restart paths on Windows.

54. **What is not established by passing tests?**
   Performance, production safety, every Windows environment, GUI scaling, or that statistical alerts are correct for every workload.

55. **What would you improve next?**
   Pipe ACLs/versioning, application-level health probes, GUI automation, controlled benchmarks and richer structured logs.