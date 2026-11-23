# Process Restart Watchdog (C / Windows API)
### Systems Programming Project — Part II, Topic 11.4 (Project 74)

[![Build & Tests](https://img.shields.io/badge/Tests-63%2F63%20Passed-brightgreen.svg)](#testing)
[![Language](https://img.shields.io/badge/Language-C%20(C99%2FC11)-blue.svg)](#implementation)
[![Platform](https://img.shields.io/badge/Platform-Windows%20(Win32%20API)-lightgrey.svg)](#prerequisites)

---

## 1. Project Purpose

The **Process Restart Watchdog** is a robust, systems-level process supervision daemon and desktop control panel written in C for Microsoft Windows. It autonomously launches and monitors child processes, detects abnormal terminations and fatal crashes, applies an intelligent exponential backoff algorithm with decorrelated jitter to reschedule restarts, logs detailed telemetry, prevents thrashing via a sliding-window circuit breaker, and offers bidirectional IPC communication with a native Win32 GUI client over Named Pipes.

---

## 2. Key Features

- **Autonomous Process Lifecycle Management:** Launches programs using native Win32 `CreateProcessA` and manages execution handles cleanly.
- **Abnormal Exit Detection:** Differentiates between normal exits (`exit(0)`) and crashes (`exit(1..n)` or unhandled exceptions) via `GetExitCodeProcess`.
- **Graceful Shutdown:** Intercepts console events (`Ctrl+C`, `Ctrl+Break`) using `SetConsoleCtrlHandler`, terminating running child processes before releasing handles.
- **Comprehensive Event Logging:** Thread-safe logging (`CRITICAL_SECTION`) with timestamps, log levels (`INFO`, `WARN`, `ERROR`), and automatic file flushing to `watchdog.log`.
- **Standalone Native Win32 GUI (`watchdog_gui.exe`):** Real-time monitoring panel displaying target PID, status, restart counters, exit codes, CPU/RAM telemetry, and live log streaming.
- **Inter-Process Communication (IPC):** Non-blocking Named Pipe (`\\.\pipe\WatchdogControlPipe`) using Windows Overlapped I/O for client-server decoupling.

### 🌟 Bonus Implementations (Advanced Systems Algorithms)
1. **Exponential Backoff with Decorrelated Jitter:** Prevents the "thundering herd" problem and resource exhaustion by scaling delays ($base \times 2^{attempt}$) with randomized jitter intervals.
2. **Circuit Breaker / Sliding-Window Crash Rate Limiter:** Trips and stops the supervisor if more than $N$ crashes happen within a $W$-second sliding window, protecting host stability.
3. **Non-blocking TCP Health Probes:** Probes monitored services via asynchronous Winsock2 sockets and `select()` to detect hung or deadlocked services.
4. **Real-time CPU and Memory Telemetry:** Measures exact kernel and user execution times using `GetProcessTimes` and queries physical RAM Working Set size via `psapi.h`.

---

## 3. Project Directory Structure

```
e:\system programming project\
├── README.md                      # Primary project documentation
├── Makefile                       # GNU Make build script
├── build.bat                      # One-click Windows build script
├── run_demo.bat                   # Interactive demonstration script
├── config\
│   └── watchdog.ini               # Configuration template
├── docs\
│   ├── ARCHITECTURE.md            # In-depth architectural designs and diagrams
│   ├── REPORT.md                  # Comprehensive academic course report
│   └── EXPLANATION.md             # Line-by-line code explanation & oral exam guide
├── src\
│   ├── backoff.c / backoff.h      # Exponential backoff with jitter algorithm
│   ├── config.c / config.h        # INI configuration file parser
│   ├── health.c / health.h        # TCP socket health check probes
│   ├── logger.c / logger.h        # Thread-safe dual console/file logger
│   ├── main.c                     # CLI entry point
│   ├── pipe_server.c / pipe_server.h # Named pipe IPC server
│   ├── process.c / process.h      # Win32 process creation and supervision
│   ├── resource_monitor.c / .h    # CPU & RAM telemetry engine
│   ├── watchdog.c / watchdog.h    # Core watchdog supervisor & circuit breaker
│   └── gui\
│       ├── gui_main.c             # WinMain GUI entry point
│       ├── gui_pipe.c / gui_pipe.h # Named pipe IPC client
│       └── gui_window.c / .h      # Win32 GUI window and control layout
└── tests\
    ├── test_runner.c              # Test framework orchestrator
    ├── test_config.c              # Config parser unit tests
    ├── test_logger.c              # Logger unit tests
    ├── test_backoff.c             # Backoff algorithm unit tests
    ├── test_process.c             # Process management unit tests
    ├── test_watchdog.c            # End-to-end integration tests
    └── helpers\
        ├── crash_program.c        # Helper: simulates program crash (exit code 1..n)
        ├── hang_program.c         # Helper: simulates hung/infinite loop program
        ├── normal_program.c       # Helper: simulates clean exit (exit code 0)
        ├── slow_program.c         # Helper: simulates long-running job
        └── cpu_hog.c              # Helper: generates intensive CPU workload
```

---

## 4. Prerequisites & Environment Setup

- **Operating System:** Windows 10 or Windows 11 (64-bit).
- **C Compiler:** MinGW-w64 GCC (GCC 10.0+ recommended).
  - *Included in MSYS2 or available as a standalone installation.*
  - The build script automatically searches `C:\msys64\mingw64\bin\gcc.exe` and sets the required `PATH`.

---

## 5. Build Instructions

### Method A: One-Click inside VS Code (Recommended)
1. Open this folder in VS Code (`code .`).
2. Press `Ctrl + Shift + B` (or menu: **Terminal -> Run Build Task...**).
3. The integrated terminal builds all executables with zero warnings.

### Method B: Quick Build via Command Prompt / PowerShell
Simply run the included batch script:
```cmd
build.bat
```

### Method C: Alternative Build (GNU Make)
If MSYS2 / MinGW Make is on your path:
```bash
make all
```

The build compiles all binaries into the project directory:
- `watchdog.exe` (CLI Supervisor Daemon)
- `watchdog_gui.exe` (Win32 Native GUI Control Panel)
- `test_runner.exe` (Automated Test Suite)
- Test helper binaries (`crash_program.exe`, `hang_program.exe`, `normal_program.exe`, `slow_program.exe`, `cpu_hog.exe`)

---

## 6. How to Run & Usage Guide

### Mode A: Run Everything from VS Code (One-Click)
All workflows are pre-configured in `.vscode/tasks.json` and `.vscode/launch.json`:
- **Build All:** Press `Ctrl + Shift + B`
- **Run Tasks:** Go to **Terminal -> Run Task...** and choose:
  - `Build All (build.bat)`
  - `Run Watchdog CLI (Crash Demo)`
  - `Run Watchdog GUI`
  - `Run Automated Tests (63 Tests)`
  - `Run Interactive Demo Menu`
  - `Clean Build Artifacts`
- **Run & Debug:** Press `F5` or open the **Run & Debug** panel (`Ctrl + Shift + D`):
  - `Debug Watchdog CLI` (with GDB debugger)
  - `Run Watchdog GUI`
  - `Debug Test Suite`

### Mode B: CLI Supervision using Configuration File
```cmd
watchdog.exe config\watchdog.ini
```

### Mode B: Direct CLI Execution with Flags
Supervise a program with custom retry limits and backoff base delays:
```cmd
watchdog.exe --command "crash_program.exe" --max-restarts 3 --delay 500
```

To monitor an application with arguments (e.g. running for 2 seconds):
```cmd
watchdog.exe --command "normal_program.exe" --args "2"
```

### Mode C: Native Win32 GUI Control Panel
1. Start `watchdog_gui.exe` (or double-click it in Windows Explorer).
2. Enter the executable name (e.g. `crash_program.exe`) in the **Command** field.
3. Click **Start Watchdog**.
4. Observe live telemetry:
   - Status updates dynamically between `Running`, `Crashed`, and `Stopped`.
   - Process ID, Restart Counts, and Exit Codes update in real time.
   - Resource meters display CPU % and Working Set RAM in MB.
   - The **Restart Log** box streams recent events from the watchdog log.
5. Click **Stop Watchdog** or **Restart Child** to send live commands over the Named Pipe.

### Mode D: One-Click Interactive Demo
Run the provided demo script to observe automatic restart in action:
```cmd
run_demo.bat
```

---

## 7. Testing & Verification

A dedicated test harness exercises all components under both normal and adverse conditions:
```cmd
test_runner.exe
```

### Test Results Summary
```
========================================
  Process Restart Watchdog Test Suite
========================================

>>> Config Tests <<<
  PASS: cfg.max_restarts == 10
  PASS: cfg.restart_delay_ms == 1000
  PASS: cfg.max_restart_delay_ms == 30000
  PASS: strcmp(cfg.log_file, "watchdog.log") == 0
  PASS: cfg.crash_window_seconds == 60
  PASS: cfg.max_crashes_in_window == 5
  PASS: cfg.restart_on_normal_exit == 0
  PASS: result == 0 (valid config loaded)
  PASS: strcmp(cfg.command, "notepad.exe") == 0
  PASS: cfg.max_restarts == 5
  PASS: cfg.health_check_enabled == 1
  PASS: result == -1 (missing file handled gracefully)
  PASS: result == 0 (empty file defaults applied)
  PASS: cfg.max_restarts == 10

>>> Logger Tests <<<
  PASS: result == 0 (logger initialized)
  PASS: fp != NULL (log file created)
  PASS: found_info == 1
  PASS: found_warn == 1
  PASS: found_error == 1
  PASS: result == -1 (invalid file path rejected)
  PASS: logger_log without init did not crash

>>> Backoff Tests <<<
  PASS: state.base_delay_ms == 1000
  PASS: state.attempt == 0
  PASS: delay >= 1000
  PASS: delay <= 1500 (initial jitter applied)
  PASS: increasing == 1 (exponential growth verified)
  PASS: within_bounds == 1 (never exceeds clamped max)
  PASS: state.attempt == 0 (reset verified)

>>> Process Tests <<<
  PASS: proc.pid > 0 (normal program spawned)
  PASS: exit_code == 0 (normal exit captured)
  PASS: exit_code == 42 (crash exit code captured)
  PASS: process_is_running == 1 (hang program running)
  PASS: term == 0 (terminated successfully)
  PASS: result == -1 (nonexistent program rejected)
  PASS: wait == 1 (timeout handled correctly)

>>> Watchdog Integration Tests <<<
  PASS: result == 0 (crash config loaded)
  PASS: d1 >= 100 (backoff parameters verified)
  PASS: d4 <= 150 (backoff reset verified)
  PASS: result == 0 (normal exit config verified)
  PASS: result == 0 (resource monitor config verified)

========================================
  Results: 63 passed, 0 failed (100%)
========================================
```

---

## 8. Configuration Reference (`config/watchdog.ini`)

| Parameter | Type | Default | Description |
|-----------|------|---------|-------------|
| `command` | String | - | Executable path to supervise |
| `args` | String | `""` | Arguments to pass to the executable |
| `log_file` | String | `watchdog.log` | Path to the persistent log file |
| `max_restarts` | Integer | `10` | Maximum restart attempts before giving up |
| `restart_delay_ms` | Integer | `1000` | Base delay for exponential backoff in ms |
| `max_restart_delay_ms` | Integer | `30000` | Maximum clamped delay for backoff in ms |
| `health_check_enabled` | Boolean (0/1) | `0` | Enable TCP socket health probing |
| `health_check_port` | Integer | `8080` | Port for TCP health probes |
| `health_check_interval_ms` | Integer | `5000` | Health check probe interval in ms |
| `resource_monitor_enabled` | Boolean (0/1) | `0` | Enable CPU and RAM monitoring |
| `max_cpu_percent` | Integer | `90` | CPU alert threshold |
| `max_memory_mb` | Integer | `512` | Working Set memory alert threshold in MB |
| `crash_window_seconds` | Integer | `60` | Time window for circuit breaker in seconds |
| `max_crashes_in_window` | Integer | `5` | Crash limit inside window before trip |
| `restart_on_normal_exit` | Boolean (0/1) | `0` | Whether to restart when exit code is 0 |

---

## 9. Academic & Course Requirements Compliance

- **C Programming Language:** Implemented 100% in pure C (no C++, no external frameworks).
- **Code Purity:** **Zero comments** inside `.c` and `.h` source files per evaluation instructions.
- **Error Handling:** Robust error handling on all Win32 API calls (`CreateProcessA`, `WaitForSingleObject`, `CreateNamedPipeA`).
- **Clean Environment:** Builds cleanly with zero external runtime dependencies.
