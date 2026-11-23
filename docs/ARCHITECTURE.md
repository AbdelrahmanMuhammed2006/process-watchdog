# Architecture Documentation: Process Restart Watchdog

## 1. System Overview

The **Process Restart Watchdog** is a high-reliability process supervision subsystem implemented in C utilizing the native Windows API (`win32`). It monitors a target child process, detects unhandled crashes and abnormal exits, applies an exponential backoff with decorrelated jitter algorithm before triggering automatic process respawning, maintains real-time resource telemetry, and exposes a bidirectional Inter-Process Communication (IPC) interface over Named Pipes for GUI control and observability.

```mermaid
flowchart TD
    subgraph Watchdog Subsystem ["watchdog.exe (CLI Core Supervisor)"]
        WInit["Initialization\n(Config, Logger, Pipe, Backoff)"] --> WSpawn["Process Launcher\n(CreateProcessA)"]
        WSpawn --> WLoop["Supervision Loop\n(WaitForSingleObject 1000ms)"]
        WLoop -->|Timeout| WPoll["Poll Telemetry\n- Health Check Probe\n- CPU & RAM Monitor\n- Named Pipe IPC Commands"]
        WPoll --> WLoop
        WLoop -->|Child Exited| WExit{"Exit Status Check"}
        WExit -->|Exit Code == 0 & !RestartNormal| WClean["Graceful Stop\n(Log & Terminate)"]
        WExit -->|Exit Code != 0 or RestartNormal| WRate{"Circuit Breaker Check\n(Crash Window Rate Limit)"}
        WRate -->|Exceeded Limit| WBreak["Trip Circuit Breaker\n(Stop Retries & Alert)"]
        WRate -->|Within Limit| WBackoff["Calculate Delay\n(Exponential Backoff + Jitter)"]
        WBackoff --> WDelay["Sleep(Backoff Delay)"]
        WDelay --> WSpawn
        CtrlC["Console Ctrl Handler\n(SIGINT / SIGBREAK)"] --> WStop["watchdog_stop()\n(Terminate Child & Cleanup)"]
    end

    subgraph IPC Interface ["Named Pipe: \\\\.\\pipe\\WatchdogControlPipe"]
        PipeServ["Named Pipe Server\n(Overlapped Duplex I/O)"]
    end

    subgraph User Interface ["watchdog_gui.exe (Win32 Native Panel)"]
        GUITimer["1-Second Refresh Timer"] -->|Send 'STATUS'| PipeServ
        PipeServ -->|Serialized State| GUIDisp["Update Status, PIDs, Metrics & ListBox Logs"]
        GUIBtns["Start / Stop / Restart Controls"] -->|Send Command| PipeServ
    end

    subgraph Monitored Target ["Child Process (e.g. crash_program.exe)"]
        ChildPID["Running Process (PID)"]
    end

    WSpawn -.-> ChildPID
    WPoll -.-> ChildPID
    WPoll <--> PipeServ
```

---

## 2. Core Modules and Subsystem Responsibilities

### 2.1 Logger Subsystem (`src/logger.h`, `src/logger.c`)
- **Responsibility:** Thread-safe logging with millisecond precision, severity levels (`LOG_INFO`, `LOG_WARN`, `LOG_ERROR`), automatic flush, and dual console/file output.
- **Concurrency Protection:** Uses Win32 `CRITICAL_SECTION` (`InitializeCriticalSection`, `EnterCriticalSection`, `LeaveCriticalSection`) to prevent race conditions during concurrent log calls.
- **Log Format:** `[YYYY-MM-DD HH:MM:SS] [LEVEL] message\n`

### 2.2 Configuration Parser (`src/config.h`, `src/config.c`)
- **Responsibility:** Parses declarative INI configuration files with whitespace trimming, comment stripping (`#`), and comprehensive default value fallbacks.
- **Configurable Parameters:**
  - `command`: Target executable name or path.
  - `args`: Command-line arguments passed to the child process.
  - `log_file`: Destination log file path.
  - `max_restarts`: Maximum allowed restart attempts.
  - `restart_delay_ms`: Base delay for restart backoff.
  - `max_restart_delay_ms`: Upper clamp for restart delay.
  - `health_check_enabled`: Flag to enable network health probes.
  - `health_check_port`: Target TCP port for health verification.
  - `health_check_interval_ms`: Frequency of health checks.
  - `resource_monitor_enabled`: Flag to enable CPU/RAM usage tracking.
  - `max_cpu_percent`: Alert threshold for CPU utilization.
  - `max_memory_mb`: Alert threshold for Working Set memory.
  - `crash_window_seconds`: Time frame for sliding crash rate calculation.
  - `max_crashes_in_window`: Maximum allowed crashes within window before circuit tripping.
  - `restart_on_normal_exit`: Boolean flag controlling whether clean exits (code 0) trigger a restart.

### 2.3 Process Management Subsystem (`src/process.h`, `src/process.c`)
- **Responsibility:** Encapsulates the Windows process lifecycle.
- **API Primitives:**
  - `CreateProcessA`: Spawns the isolated child process.
  - `WaitForSingleObject`: Non-busy timed polling on the process handle (`hProcess`).
  - `GetExitCodeProcess`: Retrieves the termination code (e.g., status 0 vs non-zero crash codes).
  - `TerminateProcess`: Forced graceful or forced teardown when stopping the supervisor.
  - `CloseHandle`: Strict resource cleanup preventing handle leaks.

### 2.4 Exponential Backoff with Jitter (`src/backoff.h`, `src/backoff.c`) — [BONUS ALGORITHM]
- **Algorithm Foundation:** Based on Amazon Web Services Architecture Research on exponential backoff and decorrelated jitter to avoid thundering-herd problems and rapid death loops.
- **Mathematical Formula:**
  $$\text{Delay}_{\text{base}} = \min(\text{base} \times 2^{\text{attempt}}, \text{max\_delay})$$
  $$\text{Jitter} = \text{rand}() \pmod{\frac{\text{Delay}_{\text{base}}}{2} + 1}$$
  $$\text{Total Delay} = \text{Delay}_{\text{base}} + \text{Jitter}$$
- **State Reset:** On successful running lifecycle without crashes, the attempt counter resets to 0.

### 2.5 Health Check Probe Subsystem (`src/health.h`, `src/health.c`) — [BONUS ALGORITHM]
- **Responsibility:** Active liveness probing over TCP sockets (similar to Kubernetes liveness probes).
- **Socket Implementation:**
  - Creates a non-blocking TCP stream socket (`ioctlsocket(sock, FIONBIO, &mode)`).
  - Initiates connection via `connect()`.
  - Uses `select()` with `writefds` and `exceptfds` along with a configurable timeout struct (`timeval`).
  - Distinguishes between successful TCP handshakes, refused connections, and network timeouts.

### 2.6 Resource Telemetry Subsystem (`src/resource_monitor.h`, `src/resource_monitor.c`) — [BONUS ALGORITHM]
- **CPU Tracking:** Uses `GetProcessTimes` to compute the ratio of user + kernel execution time over the elapsed wall-clock system time:
  $$\Delta T_{\text{CPU}} = \Delta T_{\text{kernel}} + \Delta T_{\text{user}}$$
  $$\text{CPU \%} = \frac{\Delta T_{\text{CPU}}}{\Delta T_{\text{wall}}} \times 100$$
- **Memory Tracking:** Utilizes `psapi.h` and `GetProcessMemoryInfo` to retrieve `PROCESS_MEMORY_COUNTERS.WorkingSetSize` in megabytes.

### 2.7 Circuit Breaker Crash Rate Limiter — [BONUS ALGORITHM]
- **Algorithm:** Circular timestamp buffer tracking the last 100 crash timestamps.
- **Rule:** If the count of crashes occurring within the past `crash_window_seconds` exceeds `max_crashes_in_window`, the watchdog trips the circuit breaker and shuts down to avoid thrashing system resources.

### 2.8 IPC Server & Client Subsystem (`src/pipe_server.*`, `src/gui/gui_pipe.*`)
- **Pipe Name:** `\\.\pipe\WatchdogControlPipe`
- **Protocol:** Message-oriented pipe with pipe-delimited records:
  - Request: `STATUS`, `STOP`, `RESTART`
  - Response Format:
    `Command|PID|RunningStatus|RestartCount|LastExitCode|LastRestartTime|CPU%|MemoryMB|LogTail`
- **Overlapped I/O:** Non-blocking async pipe I/O prevents the supervisor loop or the GUI thread from deadlocking.

### 2.9 Graphical User Interface (`src/gui/gui_window.*`, `src/gui/gui_main.c`)
- **Technology:** Pure C using Win32 API (`windows.h`, `commctrl.h`). Zero external heavy dependencies.
- **Features:**
  - Modern Segoe UI typography.
  - Editable command and configuration inputs.
  - Interactive Start, Stop, and Force-Restart buttons.
  - Real-time status cards (Status, PID, Restart Counter, Exit Code, CPU %, RAM MB).
  - Live scrollable execution and crash log stream.
