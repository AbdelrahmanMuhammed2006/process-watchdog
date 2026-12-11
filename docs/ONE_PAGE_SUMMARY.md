# Win32 Process Watchdog & Autonomous Resource Monitor

**System Programming** · **Repository:** `https://github.com/AbdelrahmanMuhammed2006/process-watchdog` · **12 December 2026**

**Team:** ____________________  **Student ID(s):** ____________________
| Contributor | Student ID | Contribution |
|---|---|---|
| [Verified team member] | [ID] | [Contribution] |

**Goal and architecture.** A native C supervisor launches a child, observes exit/resources, retries failures, and sends status to a separate Win32 dashboard using `\\.\pipe\WatchdogControlPipe`. `main/config` → `watchdog` → `process`, `backoff`, `resource_monitor`, `health`, `logger`, `pipe_server` → GUI.

**Process safety.** `CreateProcessA` starts the child suspended; the supervisor assigns it to a Job Object and applies `JOB_OBJECT_LIMIT_KILL_ON_JOB_CLOSE` before resume. Optional `JOB_OBJECT_LIMIT_PROCESS_MEMORY` and `JOB_OBJECT_LIMIT_ACTIVE_PROCESS` bounds are configurable. Shutdown requests `WM_CLOSE`/`CTRL_BREAK_EVENT`, waits 1.5 s, then falls back to termination.

**Four resilience/resource bonuses.** (1) Decorrelated jitter samples delay from `[base, min(cap, 3 × previous)]`. (2) CLOSED/OPEN/HALF_OPEN breaker pauses after five failures for five seconds and permits one recovery probe. (3) CPU EWMA `Eₜ = 0.3Xₜ + 0.7Eₜ₋₁`, rolling Z-score `z=(X−μ)/σ` with `z>2.5`, and monotonic working-set slope `≥1 MB/min` after five observations. (4) Job Object containment, peak job memory, and exact exit labels: `0 CLEAN_EXIT`, `1 APP_CRASH`, `0xC0000005 ACCESS_VIOLATION`, `0xC00000FD STACK_OVERFLOW`.

**GUI and demos.** The GUI plots 60-sample CPU/EWMA/RAM histories, shows restart count, MTTR, breaker state, anomalies, and logs. `[1]` Crash Loop · `[2]` Clean Exit · `[3]` Circuit Breaker · `[4]` Memory Leak · `[5]` Window App. `[S]` exports a report; `[X]` clears logs.

**Verification.** `make clean && make all && make tests`; `verify_setup.bat` checks GCC, builds and runs tests. Four suites: backoff, config, resource monitor, integration. These are functional tests, not performance benchmarks; no controlled benchmark measurements are claimed.

**Team identities above are placeholders; replace only with verified roster information.**
