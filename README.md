# Process Restart Watchdog (C / Windows API)
### Systems Programming Project — Part II, Topic 11.4 (Project 74)

[![Build & Tests](https://img.shields.io/badge/Tests-63%2F63%20Passed-brightgreen.svg)](#testing)
[![Language](https://img.shields.io/badge/Language-C%20(C99%2FC11)-blue.svg)](#implementation)
[![Platform](https://img.shields.io/badge/Platform-Windows%20(Win32%20API)-lightgrey.svg)](#prerequisites)

---

## 1. Project Purpose

The **Process Restart Watchdog** is a robust, systems-level process supervision daemon and desktop control panel written in standard C for Microsoft Windows. It autonomously launches and monitors child processes, detects abnormal terminations and fatal crashes, applies an intelligent exponential backoff algorithm with decorrelated jitter to reschedule restarts, logs detailed telemetry, prevents thrashing via a sliding-window circuit breaker, and offers bidirectional IPC communication with a native Win32 GUI client over Named Pipes.

---

## 2. Key Features

- **Autonomous Process Lifecycle Management:** Launches programs using native Win32 `CreateProcessA` and manages execution handles cleanly.
- **Abnormal Exit Detection:** Differentiates between normal exits (`exit(0)`) and crashes (`exit(1..n)` or unhandled exceptions) via `GetExitCodeProcess`.
- **Graceful Shutdown:** Intercepts console events (`Ctrl+C`, `Ctrl+Break`) using `SetConsoleCtrlHandler`, terminating running child processes before releasing handles.
- **Comprehensive Event Logging:** Thread-safe logging (`CRITICAL_SECTION`) with timestamps, log levels (`INFO`, `WARN`, `ERROR`), and automatic file flushing to `watchdog.log`.
- **Standalone Native Win32 GUI (`watchdog_gui.exe`):** Real-time monitoring panel displaying target PID, status, restart counters, exit codes, CPU/RAM telemetry, and live log streaming.
- **Inter-Process Communication (IPC):** Non-blocking Named Pipe (`\\.\pipe\WatchdogControlPipe`) using Windows Overlapped I/O for client-server decoupling.

### Bonus Implementations (Advanced Systems Algorithms)
1. **Exponential Backoff with Decorrelated Jitter:** Prevents the "thundering herd" problem and resource exhaustion by scaling delays ($base \times 2^{attempt}$) with randomized jitter intervals.
2. **Circuit Breaker / Sliding-Window Crash Rate Limiter:** Trips and stops the supervisor if more than $N$ crashes happen within a $W$-second sliding window, protecting host stability.
3. **Non-blocking TCP Health Probes:** Probes monitored services via asynchronous Winsock2 sockets and `select()` to detect hung or deadlocked services.
4. **Real-time CPU and Memory Telemetry:** Measures exact kernel and user execution times using `GetProcessTimes` and queries physical RAM Working Set size via `psapi.h`.

---

## 3. Project Directory Structure

```
e:\system programming project\
├── .vscode/                       # VS Code IDE configuration
│   ├── c_cpp_properties.json      # IntelliSense & compiler paths
│   ├── launch.json                # F5 Debugging configurations
│   ├── settings.json              # Terminal PATH & file associations
│   └── tasks.json                 # Build & run tasks (pure GCC)
├── config/
│   └── watchdog.ini               # Configuration template
├── src/
│   ├── backoff.c / backoff.h      # Exponential backoff with jitter algorithm
│   ├── config.c / config.h        # INI configuration file parser
│   ├── health.c / health.h        # TCP socket health check probes
│   ├── logger.c / logger.h        # Thread-safe dual console/file logger
│   ├── main.c                     # CLI entry point
│   ├── pipe_server.c / pipe_server.h # Named pipe IPC server
│   ├── process.c / process.h      # Win32 process creation and supervision
│   ├── resource_monitor.c / .h    # CPU & RAM telemetry engine
│   ├── watchdog.c / watchdog.h    # Core watchdog supervisor & circuit breaker
│   └── gui/
│       ├── gui_main.c             # WinMain GUI entry point
│       ├── gui_pipe.c / gui_pipe.h # Named pipe IPC client
│       └── gui_window.c / .h      # Win32 GUI window and control layout
├── tests/
│   ├── test_runner.c              # Test framework orchestrator
│   ├── test_config.c              # Config parser unit tests
│   ├── test_logger.c              # Logger unit tests
│   ├── test_backoff.c             # Backoff algorithm unit tests
│   ├── test_process.c             # Process management unit tests
│   ├── test_watchdog.c            # End-to-end integration tests
│   └── helpers/
│       ├── crash_program.c        # Helper: simulates program crash
│       ├── hang_program.c         # Helper: simulates hung program
│       ├── normal_program.c       # Helper: simulates clean exit
│       ├── slow_program.c         # Helper: simulates long-running job
│       └── cpu_hog.c              # Helper: generates intensive CPU workload
├── README.md                      # Primary project documentation
└── .gitignore                     # Git ignore rules
```

---

## 4. How to Run from VS Code (One-Click)

All build and execution workflows are configured directly inside VS Code:

### 1. Build All (`Ctrl + Shift + B`)
Press **`Ctrl + Shift + B`** in VS Code to build all binaries with GCC.

### 2. Run from VS Code Menu
Go to **Terminal -> Run Task...**:
- **`Build Watchdog (gcc)`**: Compiles `watchdog.exe`
- **`Build GUI (gcc)`**: Compiles `watchdog_gui.exe`
- **`Build Tests (gcc)`**: Compiles `test_runner.exe` and test helpers
- **`Run Watchdog (CLI)`**: Runs the watchdog CLI demo
- **`Run Watchdog GUI`**: Opens the Win32 GUI control panel
- **`Run Automated Tests`**: Runs the 63 test suite

### 3. Debug with F5
Press **`F5`** or go to **Run & Debug** (`Ctrl + Shift + D`) to run and debug with GDB.

---

## 5. Direct GCC Commands (No Scripts Needed)

You can also compile everything directly from the command line or VS Code integrated terminal:

```cmd
# Compile CLI Watchdog:
gcc -Wall -Wextra -O2 src/logger.c src/config.c src/process.c src/backoff.c src/health.c src/resource_monitor.c src/pipe_server.c src/watchdog.c src/main.c -o watchdog.exe -lws2_32 -lpsapi

# Compile GUI Control Panel:
gcc -Wall -Wextra -O2 src/gui/gui_pipe.c src/gui/gui_window.c src/gui/gui_main.c -o watchdog_gui.exe -lws2_32 -lpsapi -lgdi32 -lcomctl32 -mwindows

# Compile Tests & Helpers:
gcc -Wall -Wextra -O2 src/logger.c src/config.c src/process.c src/backoff.c src/health.c src/resource_monitor.c src/pipe_server.c src/watchdog.c tests/test_runner.c tests/test_config.c tests/test_logger.c tests/test_backoff.c tests/test_process.c tests/test_watchdog.c -Isrc -o test_runner.exe -lws2_32 -lpsapi
gcc tests/helpers/crash_program.c -o crash_program.exe
gcc tests/helpers/hang_program.c -o hang_program.exe
gcc tests/helpers/normal_program.c -o normal_program.exe
gcc tests/helpers/slow_program.c -o slow_program.exe
gcc tests/helpers/cpu_hog.c -o cpu_hog.exe
```

---

## 6. Academic Compliance

- **Language:** 100% pure standard C.
- **Code Purity:** **Zero comments** in all source and header files.
- **Tests:** 63/63 automated tests passing.
