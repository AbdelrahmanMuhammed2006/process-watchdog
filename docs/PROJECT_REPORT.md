# Win32 Process Watchdog & Autonomous Resource Monitor

**Course:** System Programming
**Repository:** `https://github.com/AbdelrahmanMuhammed2006/process-watchdog`
**Report date:** 12 December 2026
**Team:** ______________________________
**Student ID(s):** ______________________________

| Contributor | Student ID | Contribution |
|---|---|---|
| [Team member 1 — replace with verified name] | [ID] | [Contribution] |
| [Team member 2 — replace with verified name] | [ID] | [Contribution] |
| [Add rows only for confirmed contributors] | [ID] | [Contribution] |

> Identity fields are placeholders, not submitted personal data. Fill them from the course roster before submission.

## 1. Abstract

This project is a Windows-native process supervisor written in C. It starts and observes a configured child process, retries failures with capped decorrelated jitter, applies a three-state circuit breaker, and reports process/resource information to a separate Win32 dashboard over a local named pipe. The child is placed in a kill-on-close Job Object before it is resumed. Optional Job Object limits can bound process memory and the number of active processes. The monitor reports CPU, working-set memory, an exponentially weighted moving average (EWMA), a rolling CPU Z-score, and a working-set growth slope. Four automated suites exercise retry policy, configuration parsing, synthetic telemetry, and process/pipe integration.

The deliverable demonstrates native process and handle ownership, asynchronous pipe I/O, resource measurement, GUI painting, and failure recovery. It does not claim that anomaly indicators prove a memory leak or that a resource-limit breach is prevented from all forms of denial of service; the limits and signals must be interpreted in the deployment context.

## 2. Problem statement and objectives

Long-running desktop or service workloads need bounded recovery when a child exits unexpectedly. A restart loop without a cap can synchronize with other services, consume CPU, or hide persistent faults. Resource snapshots are useful for diagnosis but are noisy; a single high reading is not equivalent to a trend. A GUI also needs a safe way to observe and control the supervisor without sharing in-process state.

Objectives:

1. Start a child with correct Windows command-line quoting and deterministic handle cleanup.
2. Contain the child and descendants in a Windows Job Object with configurable limits.
3. Bound restart delays, randomize retries, and pause repeated failures with a circuit breaker.
4. Report exit status and resource signals through a local named pipe.
5. Provide an accessible desktop dashboard and deterministic demos.
6. Validate the algorithms, parser, and process/pipe interaction using repeatable tests.

## 3. Windows internals and design vocabulary

- **HANDLE:** an opaque process-local reference to a kernel object. The creator owns each process, thread, job, pipe, and event handle and must close it on every exit path. A handle value is not a PID.
- **Process and thread:** `CreateProcessA` returns a process handle, primary-thread handle, and process identifier. The command-line buffer is writable, so the implementation builds a bounded mutable buffer and quotes the executable path.
- **Job Object:** a kernel object to which processes are assigned. `JOB_OBJECT_LIMIT_KILL_ON_JOB_CLOSE` ties the supervised tree's lifetime to the job handle. The child starts suspended, receives limits and job assignment, then resumes.
- **NTSTATUS-shaped exit values:** Windows applications may return status-like 32-bit values. The logger labels four exact observed values (`0`, `1`, `0xC0000005`, `0xC00000FD`) for readability; this is a small label table, not a general NTSTATUS decoder.
- **Named pipe:** `\\.\pipe\WatchdogControlPipe` is a local IPC endpoint. The server uses message mode and overlapped operations; a fixed `WatchdogStatus` structure is exchanged with the bundled GUI.
- **PSAPI:** `GetProcessMemoryInfo` reports the child's working set. `GetProcessTimes` provides cumulative CPU time.
- **GDI/User32:** the GUI owns a message loop and controls; it draws its dashboard to a compatible bitmap and blits the result, while per-sample chart history remains in the GUI process.
- **Monotonic time:** `GetTickCount64` is used for elapsed time, sample spacing, stability windows, and breaker cooldowns; calendar time is used only for human-readable log labels.

## 4. Architecture and data flow

```mermaid
flowchart LR
  CLI[main.c / config.c] --> WD[watchdog.c policy loop]
  WD --> P[process.c]
  P --> J[Job Object]
  J --> C[supervised child and descendants]
  WD --> B[backoff.c breaker and jitter]
  WD --> R[resource_monitor.c]
  R --> PS[PSAPI / process times]
  WD --> L[logger.c]
  L --> F[watchdog.log]
  WD <--> NP[pipe_server.c / named pipe]
  NP <--> GUI[Win32 GUI / gui_pipe.c]
  GUI --> GDI[GDI dashboard and sparklines]
```

**Lifecycle sequence:** initialize configuration and logging → create the pipe → ask the breaker whether a launch is allowed → create the child suspended → configure and assign its Job Object → resume → poll exit, health, resources, and pipe commands → record exit/MTTR/peak memory → either finish, retry, or pause through OPEN → close handles during cleanup.

**Breaker sequence:** CLOSED counts failures → threshold opens the circuit and starts a monotonic cooldown → OPEN denies launches → after cooldown HALF_OPEN grants one probe → probe success closes/reset; failure reopens.

## 5. Implementation and annotated code analysis

Line references below are function anchors (stable source identifiers) rather than hard-coded line numbers, which shift as code changes.

| File / anchor | Role and reading guide |
|---|---|
| `src/main.c` — `main` | Selects CLI/config input, initializes the watchdog, runs it, and performs cleanup. Follow the return value to distinguish usage/startup failure from the supervisor's final result. |
| `src/config.c` — `trim`, `parse_int`, `config_set_defaults`, `config_load` | Normalizes key/value lines, validates integer syntax and range, and starts from defaults. Malformed or unknown entries do not become unchecked numbers. |
| `src/config.h` — `WatchdogConfig` | Declares command, retry, health, telemetry, Job Object, and clean-exit policy settings shared by CLI and supervisor. |
| `src/process.c` — `process_start` | Quotes the executable, creates the Job Object, sets extended limits, creates the process suspended, assigns it, and resumes only after assignment succeeds. Failure paths terminate/close acquired resources. |
| `src/process.c` — `process_wait`, `process_terminate`, `close_process_handles` | Distinguishes timeout from exit, obtains the exit code, requests graceful window/console shutdown, then forces termination if needed. Peak job memory is queried before the job handle is closed. |
| `src/process.h` — `ManagedProcess` | Owns process/thread/job handles, PID, running state, and peak-memory result. This ownership structure is the boundary between lifecycle mechanics and policy. |
| `src/backoff.c` — `backoff_next_delay` | Uses xorshift state to sample an integer delay from `[base, min(max, 3 × previous)]`; cap and minimum remain explicit invariants. |
| `src/backoff.c` — `backoff_breaker_allow`, `backoff_breaker_failure`, `backoff_breaker_success` | Implements CLOSED/OPEN/HALF_OPEN, monotonic cooldown, single-probe behavior, reopening, and reset. |
| `src/backoff.h` — `BackoffState` | Stores the delay bounds, pseudo-random state, failure threshold/count, breaker phase, cooldown, and probe state. |
| `src/resource_monitor.c` — `resource_monitor_collect` | Reads cumulative process CPU and working-set memory, computes CPU delta against monotonic elapsed time, and forwards one observation. |
| `src/resource_monitor.c` — `resource_monitor_observe` | Updates EWMA and rolling histories, independent static threshold flags, CPU Z-score, and memory regression slope. Alerts are telemetry; they do not automatically kill the process. |
| `src/resource_monitor.h` — `ResourceMonitor`, `ResourceMetrics` | Defines fixed-size sample windows, timestamps, output metrics, and anomaly bit flags. |
| `src/watchdog.c` — `watchdog_run` | Coordinates breaker permission, process launch, waiting, resources, health checks, retries, stable-run reset, and clean-exit policy. This is the core state machine. |
| `src/watchdog.c` — `handle_pipe_command`, `update_status`, `log_child_exit` | Implements STOP/RESTART/KILL_CHILD/CLEAR_LOGS/STATUS, serializes telemetry fields, reports MTTR/peak memory, and maps the four named exit values. |
| `src/watchdog.h` — `Watchdog` | Aggregates configuration, child ownership, breaker/monitor state, shared status, pipe, and crash-window tracking. |
| `src/health.c` — `health_check_tcp` | Uses Winsock nonblocking connect, `select` timeout, and final `SO_ERROR`. Every path closes the socket and calls `WSACleanup`. |
| `src/health.h` — `health_check_tcp` | Declares the bounded TCP check used only when configured. |
| `src/logger.c` — `logger_log`, `logger_clear`, `logger_close` | Serializes timestamped lines, updates the file and pipe replay ring, and closes logger synchronization/resources. |
| `src/logger.h` — `LogLevel` | Declares severity and logger lifecycle API. |
| `src/pipe_server.c` — `pipe_server_create` | Creates the single-instance duplex message pipe with overlapped I/O. |
| `src/pipe_server.c` — `pipe_server_send_status`, `pipe_server_read_command` | Transfers a snapshot and bounded command data; wait/operation timeouts avoid indefinite blocking. |
| `src/pipe_server.h` — `WatchdogStatus` | Defines the binary shared status contract and the 100-line replay capacity. The GUI and watchdog must be built from matching headers. |
| `src/gui/gui_main.c` — `WinMain` | Enters the GUI subsystem, creates the top-level window, and runs its message loop. |
| `src/gui/gui_window.c` — `WndProc`, `launch_supervisor`, `update_telemetry` | Owns controls, supervisor tracking, presets, status snapshots, log list, fallback file reading, and user actions. `WM_TIMER` refreshes, `WM_COMMAND` dispatches, `WM_PAINT` draws. |
| `src/gui/gui_window.c` — `draw_dashboard`, `draw_sparkline` | Draws cards/badges and 60-sample histories using GDI; paint uses an off-screen compatible bitmap where available. |
| `src/gui/gui_window.h` — `IDC_*` | Defines the resource IDs routed by `WM_COMMAND`. |
| `src/gui/gui_pipe.c` — `gui_pipe_connect`, `gui_pipe_request_status`, `gui_pipe_send_command` | Opens message-mode client pipe, requests the fixed status payload, sends commands, and closes the handle. |
| `src/gui/gui_pipe.h` — GUI pipe declarations | Shares the status payload definition and declares GUI IPC functions. |
| `tests/test.h` — `TEST_ASSERT` | Minimal assertion macro and suite declarations. |
| `tests/test_runner.c` — `main` | Runs the four named suites and returns failure if a suite fails. |
| `tests/test_backoff.c` — `test_backoff` | Checks jitter range/variation, cap, reset, and breaker transitions. |
| `tests/test_config.c` — `test_config` | Checks whitespace/comments/malformed input/defaults/bounds and missing configuration behavior. |
| `tests/test_resource_monitor.c` — `test_resource_monitor` | Feeds synthetic samples to check EWMA, Z-score, thresholds, and growth slope. |
| `tests/test_integration.c` — `test_integration` | Starts real built watchdog and dummy target processes, connects to the named pipe, checks status/log replay/clear/restart behavior, and now includes status-log filtering regression assertions. |
| `tests/dummy_target.c` — `main`, window procedure | Provides deterministic sleep/exit outcomes, a visible docked test app with crash button, and a gradual allocation target. |

### Line-level code map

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

## 6. Algorithms, state and derivations

### 6.1 Retry jitter and breaker

Let base delay be `b`, configured maximum be `m`, and previous delay be `p`. The implementation samples an integer:

`d_next ∈ [b, min(m, 3p)]`.

The first delay begins from the configured base. Later randomization reduces retry synchronization between multiple supervisors; the cap bounds waiting. The pseudo-random generator is xorshift, suitable for jitter but not cryptography.

The breaker counts consecutive failures while CLOSED. At the configured threshold (five in the implementation) it enters OPEN for five seconds. Once the cooldown elapses, one HALF_OPEN probe may be admitted. A probe failure reopens the breaker. `backoff_breaker_success` or a 30-second stable run closes and resets failure/delay state.

### 6.2 CPU EWMA and rolling Z-score

Process CPU usage is computed as:

`CPU% = 100 × Δ(kernel_time + user_time) / Δ(monotonic_wall_time)`.

Both time deltas are converted to 100-nanosecond units. First observation has no prior interval, so it reports zero.

`E_t = 0.3 X_t + 0.7 E_(t-1)`.

The Z-score compares the latest `X_t` with the stored prior CPU samples: `z=(X_t-μ)/σ`. At least four baseline samples are required; a near-zero baseline variance uses a special strictly-higher-than-baseline signal. The anomaly threshold is `z > 2.5`. This is a relative spike indicator, separate from the configured static CPU threshold.

### 6.3 Memory-growth slope

The monitor records up to eight working-set observations and monotonic sample times. With at least five observations, it first requires nondecreasing measured working-set values. It then computes least-squares slope:

`slope = Σ((t_i - mean(t))(M_i - mean(M))) / Σ((t_i - mean(t))²)`.

Time is expressed in minutes, memory in MB. A slope at least `1 MB/min` sets the memory-growth anomaly bit. Working-set growth is a suspicion signal, not proof of a programming-language heap leak.

### 6.4 Job Object sandbox and shutdown

The child is created with `CREATE_SUSPENDED`; then `CreateJobObjectA`, `SetInformationJobObject`, and `AssignProcessToJobObject` apply kill-on-close and optional memory/process-count limits before `ResumeThread`. Graceful stop posts `WM_CLOSE` to child windows and sends `CTRL_BREAK_EVENT`, waits 1.5 seconds, then uses `TerminateProcess`/job termination if necessary. This project does not claim a security boundary equivalent to a restricted token or AppContainer.

### 6.5 Exit labels and MTTR

The application labels exactly these observed exit values: `0 → CLEAN_EXIT`, `1 → APP_CRASH`, `0xC0000005 → ACCESS_VIOLATION`, and `0xC00000FD → STACK_OVERFLOW`; other values remain represented by their hexadecimal code. `child_mttr_ms` is the elapsed monotonic time from child start to the observed exit; it is an observed lifetime/repair metric field, not a benchmark of successful service restoration.

## 7. Tests, demos and evidence

Run `make clean && make all && make tests` (or `verify_setup.bat` from a configured MinGW-w64/MSYS2 environment). `make all` includes tests and the explicit `make tests` invokes them again.

| Suite | Verified behavior |
|---|---|
| Backoff | Delay range and cap, randomization, reset, and CLOSED/OPEN/HALF_OPEN transitions. |
| Config | Trimmed settings, comments, malformed values, defaults, bounds, and missing file result. |
| Resource monitor | Synthetic EWMA/Z-score/static-threshold/memory-slope outcomes. |
| Integration | Real Windows processes and pipe status, restart behavior, decoded crash logging, Job Object telemetry, and filtered stale log snapshots. |

| GUI demo | Expected observation |
|---|---|
| [1] Crash Loop | Exit-1 target is retried using configured 400 ms initial delay and 3 attempts. |
| [2] Clean Exit | Exit-0 target completes without clean-exit restart. |
| [3] Circuit Breaker | Repeated failures progress from CLOSED to OPEN. |
| [4] Memory Leak | Dummy target allocates about 1 MB per second; working-set slope may raise a memory-growth flag after enough samples. |
| [5] Window App | Visible 360×260 child docks beside dashboard; normal close/Simulate Crash exercises restart policy. |

**Screenshots captured from the running Windows GUI:** `docs/assets/gui_overview.png`, `gui_memory_leak.png`, and `gui_side_by_side.png`. The side-by-side capture masks only the uncovered desktop area; both application windows remain authentic captures. `vscode_workspace.png` is an explicitly labeled annotated workspace illustration, not a VS Code screenshot.

**Benchmarks:** no controlled performance benchmark (CPU overhead, launch latency distribution, memory overhead, or throughput) was run for this report. Therefore no measured benchmark values are claimed. Test outcomes are functional checks, not performance measurements.

## 8. Limitations, security considerations and future work

- The named pipe is local IPC with a fixed binary struct and no version negotiation or authentication in this prototype; pipe ACLs and protocol versioning should be reviewed before multi-user production deployment.
- The process-memory Job Object limit is optional and may terminate a target when exceeded. The active-process limit can intentionally block child creation. Choose limits for the application, not from demo defaults.
- Resource-monitor samples are coarse observations. CPU can vary with machine load, and working set includes mapped/shared pages; neither a CPU spike nor a rising working set alone proves a defect.
- The exit-code label table is intentionally narrow. General NTSTATUS interpretation needs a documented status namespace and provenance.
- Health checking is optional TCP reachability; it does not prove application-level correctness.
- GUI behavior is built and its controls are exercised by the app, but visual layout can vary with display scaling/theme. Captured screenshots document one environment only.
- Future improvements: named-pipe ACL/versioning, structured log format, a service-mode SCM host, richer application health probes, configurable monitor windows, automated GUI interaction tests, and controlled performance benchmarks.

## 9. References and API index

**Project source:** `https://github.com/AbdelrahmanMuhammed2006/process-watchdog`
**Microsoft Learn reference titles:** Process and Thread Functions; Job Objects; Named Pipes; Pipe Functions; Process Status API; GetProcessTimes; GDI; Window Procedures; Winsock 2 reference. Search these titles in Microsoft Learn for the current signatures and platform constraints.

**API index:** process — `CreateProcessA`, `ResumeThread`, `WaitForSingleObject`, `GetExitCodeProcess`, `TerminateProcess`; Job Object — `CreateJobObjectA`, `SetInformationJobObject`, `AssignProcessToJobObject`, `QueryInformationJobObject`, `TerminateJobObject`; IPC — `CreateNamedPipeA`, `ConnectNamedPipe`, `CreateFileA`, `ReadFile`, `WriteFile`, `CancelIoEx`, `GetOverlappedResult`; measurement — `GetProcessTimes`, `GetProcessMemoryInfo`, `GetTickCount64`; GUI — `RegisterClassExA`, `CreateWindowExA`, `GetMessageA`, `DispatchMessageA`, `BeginPaint`, `EndPaint`, `BitBlt`, `MoveToEx`, `LineTo`; health — `WSAStartup`, `socket`, `ioctlsocket`, `connect`, `select`, `getsockopt`, `closesocket`.
