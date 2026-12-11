# Process Restart Watchdog

A Windows supervisor for launching a child process, observing its health, and restarting it after failures. The project is written in C and uses Win32 process, synchronization, named-pipe, and GUI APIs.

## Architecture

- `src/process.c` owns child-process creation, waiting, graceful-then-forced shutdown, and a kill-on-close Job Object. Optional per-process memory and active-process limits use `job_memory_limit_enabled` and `max_active_processes`; peak job memory is reported at exit.
- `src/watchdog.c` coordinates restart policy, crash-rate limits, health checks, telemetry, and the control pipe.
- `src/backoff.c` implements decorrelated-jitter delays and a CLOSED/OPEN/HALF_OPEN circuit breaker.
- `src/resource_monitor.c` samples CPU and working-set memory, then computes static-threshold flags, an EWMA, a rolling CPU Z-score, and a monotonic memory-growth slope.
- `src/config.c` loads key/value settings and applies safe bounds while preserving defaults for malformed values.
- `src/pipe_server.c` exposes status and STOP/RESTART commands through `\\.\pipe\WatchdogControlPipe`; `src/gui/` contains the dashboard client.
- `src/health.c` performs a bounded TCP connectivity check when enabled.

## Build

Install MSYS2 MinGW-w64 with GCC and GNU Make (or MinGW-w64 GCC alone for the batch fallback), then run from the repository root:

```bat
build.bat all
build.bat core
build.bat gui
build.bat tests
build.bat clean
```

The equivalent Make targets are `all`, `core`, `gui`, `tests`, and `clean`. `build.bat` prefers `make` when available and otherwise compiles the selected target directly with `gcc`. Binaries are written to `build/`. Core and tests link `-lpsapi`; GUI links `-lgdi32 -luser32 -lcomctl32 -lpsapi` plus the Winsock/math libraries used by the shared core.

## Run

Start a process directly:

```bat
build\watchdog.exe --command "C:\Program Files\Worker\worker.exe" --args "--service" --max-restarts 10 --delay 1000
```

Or pass a configuration file:

```ini
command=C:\Program Files\Worker\worker.exe
args=--service
log_file=watchdog.log
max_restarts=10
restart_delay_ms=1000
max_restart_delay_ms=30000
health_check_enabled=0
health_check_port=8080
health_check_interval_ms=5000
resource_monitor_enabled=1
max_cpu_percent=90
max_memory_mb=512
crash_window_seconds=60
max_crashes_in_window=5
restart_on_clean_exit=0
job_memory_limit_enabled=0
max_active_processes=0
```

The GUI is `build\watchdog-gui.exe`; place it beside `build\watchdog.exe` and `build\dummy_target.exe`. The dashboard docks at the work-area origin and keeps its Window App demo docked beside it.

## GUI user manual and live demo

The Command field accepts a target executable; use **Browse...** to choose an `.exe`. Arguments are passed to that process. Max Retries limits restart attempts, and Delay (ms) sets the initial capped-jitter retry delay.

The control bar provides **Start Supervisor**, **Stop Supervisor**, **Restart Child**, and **Kill Child (Crash)**. **Always Restart (even Exit 0)** enables `restart_on_clean_exit`. Numbered presets are: **[1] Crash Loop** (`--exit-code 1 --sleep 150`, 3 retries, 400 ms); **[2] Clean Exit** (`--exit-code 0 --sleep 200`, restart disabled); **[3] Circuit Breaker** (exit 1 after 50 ms, 6 retries, 300 ms); **[4] Memory Leak** (allocates 1 MB/s); and **[5] Window App**, a visible app with a crash button that is restarted when closed. Presets stop the previous GUI-owned session before starting. **[?] Help / Guide**, **[X] Clear Logs**, and **[S] Save Report** provide the utility actions; the report is written beside the GUI as `watchdog_report.txt`. Closing the dashboard stops its tracked supervisor Job Object; the watchdog's child Job Object cleans up the supervised process tree without affecting unrelated processes.

The supervisor and child cards show process state, PID, restart count, MTTR, last exit, and peak job memory. The breaker badge is green for CLOSED, amber for HALF_OPEN, and red for OPEN. CPU displays current load, EWMA, rolling Z-score, and 60-sample CPU/EWMA sparklines; Z > 2.5 and configured CPU/RAM thresholds are red alerts. Memory shows working-set size, growth slope, a 60-sample sparkline, and a red MEMORY LEAK badge when sustained growth is detected. Exit codes decode CLEAN_EXIT, APP_CRASH, ACCESS_VIOLATION (`0xC0000005`), and STACK_OVERFLOW (`0xC00000FD`).

For a quick walkthrough, run presets **[1]** through **[5]** in order. Watch **[3]** move the breaker from CLOSED to OPEN; **[4]** grows working-set RAM; closing or pressing Simulate Crash in **[5]** restarts the docked app. Finish by exporting **[S] Save Report** or stopping the supervisor.

## Resilience and telemetry

The first retry uses the configured base delay. Later delays are sampled from `base` to `min(max, 3 × previous)` and capped at `max`. Five consecutive failures open the breaker for five seconds; one HALF_OPEN probe is allowed after the cooldown. A process that remains healthy for 30 seconds resets the breaker and delay history.

CPU uses process CPU time divided by monotonic wall time. The EWMA is `0.3 × current + 0.7 × previous`. The CPU Z-score compares a sample to up to eight preceding samples and flags values above 2.5 after four baseline samples. Memory growth requires at least five monotonic samples and a linear-regression slope of at least 1 MB/min. CPU and memory static limits remain independently configurable.

Shutdown posts `WM_CLOSE` to the child's windows and sends `CTRL_BREAK_EVENT`, waits 1.5 seconds, then calls `TerminateProcess` if the child has not exited. The child is assigned to a Job Object with `JOB_OBJECT_LIMIT_KILL_ON_JOB_CLOSE`; optional `JOB_OBJECT_LIMIT_PROCESS_MEMORY` and `JOB_OBJECT_LIMIT_ACTIVE_PROCESS` bounds are configured with `job_memory_limit_enabled=1` and `max_active_processes=N`. Named-pipe status is a fixed `WatchdogStatus` structure shared by the bundled GUI and watchdog build.

## Tests and verification

`build.bat tests` builds and runs unit coverage for backoff, configuration, and resource metrics, then starts a dummy child under the watchdog and queries its named-pipe status.

## Submission and study materials

- **[Executive one-page summary (PDF)](docs/ONE_PAGE_SUMMARY.pdf)** — printable A4 brief with an inline, verified repository QR code. [HTML source](docs/ONE_PAGE_SUMMARY.html) · [Markdown source](docs/ONE_PAGE_SUMMARY.md).
- **[Complete academic reference — PDF](docs/Process_Watchdog_Complete_Reference.pdf)** — concise English A4 executive reference covering architecture, Win32 internals, focused code snippets, all source/test file roles, GUI controls, demos, formulas, screenshots, and viva Q&A. [Offline HTML source](docs/Process_Watchdog_Complete_Reference.html).
- [Project report (Markdown)](docs/PROJECT_REPORT.md) and [offline printable report](docs/PROJECT_REPORT.html)
- [Viva study guide](docs/VIVA_STUDY_GUIDE.md)
- [Interactive desktop team guide](docs/TEAM_MASTER_GUIDE.html), [Android edition](docs/TEAM_MASTER_GUIDE_ANDROID.html), and [iPhone edition](docs/TEAM_MASTER_GUIDE_IPHONE.html)
- [Foldable pocket cheatsheet](docs/POCKET_CHEATSHEET.html)
- [Setup/build/test verification](verify_setup.bat)
- [Screenshots and annotated workspace render](docs/assets/)

All HTML guides embed their styles, scripts, diagrams, and screenshot data locally; they are designed to work offline when opened from a file, removable storage, or a messaging-app attachment. Team/student fields are marked as not supplied until verified roster information is available. Performance claims distinguish measured results from values that have not been benchmarked.
