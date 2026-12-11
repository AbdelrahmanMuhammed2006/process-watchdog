# Process Restart Watchdog

A Windows supervisor for launching a child process, observing its health, and restarting it after failures. The project is written in C and uses Win32 process, synchronization, named-pipe, and GUI APIs.

## Architecture

- `src/process.c` owns child-process creation, waiting, and graceful-then-forced shutdown.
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
```

The GUI is `build\watchdog-gui.exe`; place it beside `build\watchdog.exe`. Its dashboard shows child state, breaker state, CPU/RAM telemetry, anomaly flags, and recent log output.

## GUI user manual and live demo

The Command field accepts a target executable; use **Browse...** to choose an `.exe`. Arguments are passed to that process. Max Retries limits restart attempts, and Delay (ms) sets the initial capped-jitter retry delay.

**Start** launches a supervisor; **Stop** requests orderly supervisor shutdown; **Restart** restarts its child. **Always Restart (even Exit 0)** enables `restart_on_clean_exit`. **[!] Crash Demo** repeatedly exits with an error, **[OK] Clean Exit** exits successfully, **[CB] Breaker Demo** repeatedly fails to exercise the breaker, and **[APP] Window Demo** relaunches a visible test window after it is closed. **[?] Help** opens the built-in guide; **[X] Clear Logs** truncates the supervisor's log file and clears the live log view. The GUI replays recent pipe logs and retains telemetry after disconnect, appending any remaining log entries from disk. Closing the dashboard closes its Job Object, terminating its supervisors and descendants.

The supervisor and child cards show process state, PID, and restart count. The breaker badge is green for CLOSED, amber for HALF_OPEN, and red for OPEN. CPU displays the current sample, EWMA, and rolling Z-score; Z > 2.5 and configured CPU/RAM thresholds are red alerts. Memory shows working-set size and growth slope; detected anomalies and recent log entries update as telemetry changes.

For a quick walkthrough, start the GUI, click **[OK] Clean Exit** to see a normal exit, then **[!] Crash Demo** to watch retries and breaker telemetry. Click **[APP] Window Demo**, close the "Watchdog Test App" window, and observe a clean-exit restart. Choose a long-running executable with **Browse...**, click **Start**, inspect CPU/RAM indicators, clear the log with **[X] Clear Logs**, and finish with **Stop** or close the dashboard to terminate the job tree.

## Resilience and telemetry

The first retry uses the configured base delay. Later delays are sampled from `base` to `min(max, 3 × previous)` and capped at `max`. Five consecutive failures open the breaker for five seconds; one HALF_OPEN probe is allowed after the cooldown. A process that remains healthy for 30 seconds resets the breaker and delay history.

CPU uses process CPU time divided by monotonic wall time. The EWMA is `0.3 × current + 0.7 × previous`. The CPU Z-score compares a sample to up to eight preceding samples and flags values above 2.5 after four baseline samples. Memory growth requires at least five monotonic samples and a linear-regression slope of at least 1 MB/min. CPU and memory static limits remain independently configurable.

Shutdown posts `WM_CLOSE` to the child's windows and sends `CTRL_BREAK_EVENT`, waits 1.5 seconds, then calls `TerminateProcess` if the child has not exited. Named-pipe status is a fixed `WatchdogStatus` structure shared by the bundled GUI and watchdog build.

## Tests and verification

`build.bat tests` builds and runs unit coverage for backoff, configuration, and resource metrics, then starts a dummy child under the watchdog and queries its named-pipe status.

See [the one-page summary](docs/ONE_PAGE_SUMMARY.md), [printable HTML summary](docs/ONE_PAGE_SUMMARY.html), and [viva study guide](docs/VIVA_STUDY_GUIDE.md) for design and API details.
