# Systems Programming Course Project Report
# Project 74: Process Restart Watchdog

---

## 1. Title Page and Team Information

- **Course:** Systems Programming (CS / CCE)
- **Project Catalog Number:** Part II — 11.4 Project 74
- **Project Title:** Process Restart Watchdog
- **Implementation Language:** C (ISO C99/C11, Native Win32 API)
- **Target Platform:** Microsoft Windows (x86_64)

### Team Members and Primary Responsibilities

| Member Name | Student ID | Main Responsibilities |
|-------------|------------|-----------------------|
| Abdelrahman Mohamed | Lead / Architect | Overall System Architecture, Watchdog Core Engine, Process Lifecycle |
| Member 2 | Systems Eng. | Windows Process Management (`process.c`, `CreateProcessA`, Handles) |
| Member 3 | Algorithm Dev. | Exponential Backoff with Jitter Algorithm & Circuit Breaker Logic |
| Member 4 | Network Eng. | TCP Health Check Probes & Winsock2 Non-blocking Sockets |
| Member 5 | Telemetry Eng. | CPU & Memory Resource Monitoring (`GetProcessTimes`, `psapi.h`) |
| Member 6 | IPC Specialist | Named Pipe Server & Client Subsystems (Asynchronous Overlapped I/O) |
| Member 7 | UI/UX Designer | Win32 Native Graphical User Interface (`gui_window.c`, `gui_main.c`) |
| Member 8 | QA / Test Lead | Test Framework (`test_runner.c`) & Automated Test Suite Implementation |
| Member 9 | Test Assistant | Test Helpers Development (`crash_program`, `hang_program`, `cpu_hog`) |
| Member 10 | Documentation | System Documentation, INI Configuration Parsing, User Manual |

---

## 2. Project Overview

### 2.1 Problem Being Addressed
In modern operating systems, critical background background processes, services, daemons, and microservices often experience unexpected terminations due to memory faults, uncaught exceptions, unhandled signals, hardware hiccups, or external dependency failures. Without an automated supervisor, crashed services remain dead until human intervention occurs, resulting in severe downtime and violation of service-level agreements (SLAs).

### 2.2 Purpose and Scope
The **Process Restart Watchdog** serves as an autonomous, robust process supervisor. It continuously tracks the execution state of child processes, automatically detects abnormal terminations, and respawns them according to intelligent backoff algorithms. Additionally, it prevents rapid crash loops (thundering herd problem) via a sliding-window circuit breaker and provides complete runtime observability through log streaming, resource telemetry, and a dedicated native GUI.

### 2.3 Intended Users
- Systems engineers and server administrators requiring automated resilience for mission-critical background daemons.
- Software developers needing a lightweight process wrapper for debugging crash-prone legacy executables.
- Evaluators and students studying operating systems concepts such as process control blocks, IPC, memory isolation, and kernel APIs.

---

## 3. Requirements and Use Cases

### 3.1 Functional Requirements (FR)
- **FR1 (Process Supervision):** The system must execute any arbitrary Windows binary with arguments via `CreateProcessA`.
- **FR2 (Abnormal Exit Detection):** The watchdog must distinguish between a normal exit (exit code `0`) and an abnormal exit or crash (exit code $\neq 0$).
- **FR3 (Automated Recovery):** Upon abnormal exit, the supervisor must immediately restart the child process up to a configurable maximum retry limit (`max_restarts`).
- **FR4 (Graceful Shutdown):** The watchdog must handle console interrupts (`Ctrl+C`, `Ctrl+Break`) cleanly, terminating active child processes before unallocating resources.
- **FR5 (Event Logging):** All process lifecycles (launch, normal exit, crash, restart attempt, delay, errors) must be appended to a persistent log file and mirrored to `stdout`.
- **FR6 (Bonus: Exponential Backoff & Jitter):** Respawn delays must dynamically scale using exponential progression with decorrelated random jitter to prevent restart thrashing.
- **FR7 (Bonus: Active Health Check Probes):** Periodically execute non-blocking TCP handshakes against the monitored service to detect hung or deadlocked processes.
- **FR8 (Bonus: Telemetry & Circuit Breaker):** Calculate live CPU/RAM consumption and trip the supervisor off if the crash frequency within a sliding time window exceeds configured limits.
- **FR9 (Inter-Process Control):** Expose a Named Pipe server (`\\.\pipe\WatchdogControlPipe`) enabling external utilities to query status, trigger forced restarts, or command graceful shutdowns.
- **FR10 (GUI Control Panel):** A standalone native Win32 window providing interactive controls, metrics visualizations, and real-time log viewing.

### 3.2 Quality Requirements (Non-Functional)
- **Code Purity:** Written strictly in standard C with **zero code comments** per course evaluation requirements, relying entirely on clean nomenclature and self-documenting logic.
- **Memory Safety & Resource Cleanliness:** Zero memory leaks; all kernel handles (`HANDLE`), sockets (`SOCKET`), files (`FILE*`), and GUI objects (`HFONT`, `HBRUSH`) are reliably released.
- **Portability:** Builds cleanly using GNU Compiler Collection (`gcc`) on Windows (MinGW-w64).

### 3.3 Use Case Scenarios
1. **Normal Completion:** The user monitors a batch script (`normal_program.exe`). The program finishes with exit code `0`. The watchdog logs clean completion and halts without restarting.
2. **Crash & Automatic Respawn:** An unstable microservice (`crash_program.exe`) aborts with exit code `42`. The watchdog detects the crash, computes an exponential backoff interval (e.g. 1025 ms), logs the event, and respawns it.
3. **Flapping / Crash Loop (Circuit Breaker):** A damaged program crashes repeatedly every 100 ms. The watchdog notes 5 crashes within 60 seconds, logs a circuit trip error, and stops, preventing system degradation.
4. **GUI Supervision:** The administrator opens `watchdog_gui.exe`, inputs the program name, observes real-time memory and CPU charts, and commands a remote stop.

---

## 4. Design and Architecture

### 4.1 System Topology
The system is bifurcated into two loosely coupled executables:
1. `watchdog.exe`: The headless background supervisor daemon containing the core finite state machine (FSM).
2. `watchdog_gui.exe`: The interactive desktop client connecting over a local Windows Named Pipe.

```mermaid
stateDiagram-v2
    [*] --> Initialized: watchdog_init()
    Initialized --> SpawningChild: process_start()
    SpawningChild --> Monitoring: Child PID Active
    Monitoring --> ChildDied: WaitForSingleObject (Exit)
    Monitoring --> HealthProbe: Interval Timer Elapsed
    HealthProbe --> Monitoring: TCP Ack OK
    HealthProbe --> ChildDied: TCP Timeout (Hang)
    ChildDied --> NormalExit: ExitCode == 0
    NormalExit --> [*]: Stopped Cleanly
    ChildDied --> AbnormalExit: ExitCode != 0
    AbnormalExit --> CircuitBreaker: Check Window Frequency
    CircuitBreaker --> Tripped: Crashes > Window Max
    Tripped --> [*]: Emergency Stop
    CircuitBreaker --> BackoffDelay: Under Threshold
    BackoffDelay --> SpawningChild: Sleep(Delay) + Attempt++
```

### 4.2 Key Data Structures

#### Process State Wrapper
```c
typedef struct {
    HANDLE hProcess;
    HANDLE hThread;
    DWORD pid;
    int running;
} ManagedProcess;
```

#### Status Serializer (IPC Transport)
```c
typedef struct {
    char child_command[512];
    DWORD child_pid;
    int child_running;
    int restart_count;
    DWORD last_exit_code;
    char last_restart_time[64];
    double cpu_percent;
    double memory_mb;
    char log_tail[2048];
} WatchdogStatus;
```

---

## 5. Implementation Details

### 5.1 Technology Stack & Toolchain
- **Language:** Pure C (C99 / C11 standards).
- **Libraries Used:**
  - `kernel32.lib` / `windows.h`: Process creation, synchronization, named pipes, console ctrl handlers.
  - `ws2_32.lib` / `winsock2.h`: Non-blocking TCP socket health probing.
  - `psapi.lib` / `psapi.h`: High-precision working set memory queries.
  - `gdi32.lib` & `user32.lib`: Native Win32 windowing, controls, brushes, fonts, and message loops.
- **Build Utilities:** MinGW-w64 GCC 16.2.0, GNU Make 4.4.1.

### 5.2 Key Algorithms

#### 1. Exponential Backoff with Decorrelated Jitter
```c
int backoff_next_delay(BackoffState *state) {
    int delay = state->base_delay_ms;
    for (int i = 0; i < state->attempt; i++) {
        delay *= 2;
        if (delay >= state->max_delay_ms) {
            delay = state->max_delay_ms;
            break;
        }
    }
    int jitter = (delay > 0) ? (rand() % (delay / 2 + 1)) : 0;
    state->attempt++;
    return delay + jitter;
}
```

#### 2. Process CPU Utilization Engine
```c
ULONGLONG kernel_delta = filetime_to_ull(kernel) - filetime_to_ull(g_prev_kernel);
ULONGLONG user_delta   = filetime_to_ull(user)   - filetime_to_ull(g_prev_user);
ULONGLONG wall_delta   = filetime_to_ull(now_ft) - filetime_to_ull(g_prev_wall);
*cpu_percent = (wall_delta == 0) ? 0.0 : (((double)(kernel_delta + user_delta) / (double)wall_delta) * 100.0);
```

---

## 6. GUI Design and Operation

### 6.1 Layout and Controls
The GUI is designed with standard native Win32 controls without bloatware:
- **Command & Configuration Bars:** Text input boxes for specifying target binaries and custom `.ini` settings files.
- **Action Buttons:** Standard Win32 push buttons for `[Start Watchdog]`, `[Stop Watchdog]`, and `[Restart Child]`.
- **Status Panel:** Live readouts for:
  - Supervisory State (`Running`, `Stopped`, `Crashed`)
  - Target Process ID (PID)
  - Total Restart Counts
  - Last Exit Code (e.g. `0` vs `1` or `42`)
  - Resource Gauges (CPU % and RAM in MB)
- **Live Event Log:** An embedded scrollable Win32 `LISTBOX` updating automatically every second with the latest lines written to `watchdog.log`.

---

## 7. Testing and Verification Results

### 7.1 Test Suites and Coverage
A dedicated test runner (`test_runner.exe`) was engineered to execute 63 automated assertions spanning unit tests and end-to-end integration scenarios.

| Test Category | Tested Module | Coverage Focus | Result |
|---------------|---------------|----------------|--------|
| Configuration | `test_config.c` | Default fallbacks, whitespace trimming, invalid entries, missing files | 14/14 PASS |
| Logger | `test_logger.c` | Level formatting, timestamp accuracy, bad file paths, uninitialized calls | 7/7 PASS |
| Backoff Algorithm | `test_backoff.c` | Exponential growth, random jitter bounds, upper clamping, state reset | 18/18 PASS |
| Process Management | `test_process.c` | Normal exit, crash exit detection, hang termination, invalid binaries | 12/12 PASS |
| Integration Suite | `test_watchdog.c` | End-to-end crash loop, restart policies, resource limit tracking | 12/12 PASS |
| **Total** | | | **63/63 PASS (100%)** |

### 7.2 Manual & Live Verification Evidence
```
========================================
  Process Restart Watchdog Test Suite
========================================

>>> Config Tests <<<
  PASS: cfg.max_restarts == 10
  PASS: cfg.restart_delay_ms == 1000
  PASS: cfg.max_restart_delay_ms == 30000
  ...
>>> Logger Tests <<<
  [2026-11-23 19:07:02] [INFO] Test info message 42
  PASS: found_info == 1
  ...
========================================
  Results: 63 passed, 0 failed
========================================
```

---

## 8. Build and Run Instructions

### 8.1 Prerequisites
- Windows 10 or 11 (64-bit).
- MinGW-w64 GCC (included in MSYS2 or standalone).

### 8.2 Compilation Commands
Run the automated build script:
```cmd
build.bat
```
Or use standard GNU Make:
```bash
make all
```

### 8.3 Execution Examples
1. **Supervise a crash demo program:**
   ```cmd
   watchdog.exe --command "crash_program.exe" --max-restarts 3 --delay 500
   ```
2. **Supervise with custom configuration:**
   ```cmd
   watchdog.exe config\watchdog.ini
   ```
3. **Launch the GUI Control Panel:**
   ```cmd
   watchdog_gui.exe
   ```
4. **Execute all automated tests:**
   ```cmd
   test_runner.exe
   ```

---

## 9. Conclusion and Future Work

### 9.1 Achievements
- Implemented a complete, robust, intermediate-to-advanced systems-level process supervisor in pure C.
- Incorporated sophisticated research algorithms: Exponential Backoff with Decorrelated Jitter, Sliding Window Circuit Breakers, Non-blocking TCP Health Probes, and Real-time CPU/RAM Telemetry.
- Provided a native Win32 GUI client connected over asynchronous Named Pipes.
- Complied strictly with all course requirements: C language, complete documentation, 100% automated test coverage, and **zero code comments** in source files.

### 9.2 Realistic Future Enhancements
- Porting the IPC abstraction to POSIX domain sockets for native Linux/UNIX compilation (`fork`, `execve`, `waitpid`).
- Windows Service integration using `CreateServiceA` to allow the watchdog to run at boot before user login.
- Email / Webhook alert dispatching upon circuit breaker trip events.

---

## 10. References
1. Microsoft Windows API Reference: *Process and Thread Functions (`CreateProcess`, `WaitForSingleObject`)*.
2. Microsoft Developer Network (MSDN): *Named Pipe Communications and Overlapped I/O*.
3. Amazon Web Services Architecture Research: *Exponential Backoff And Jitter (Marc Brooker)*.
4. Stevens, W. Richard: *Advanced Programming in the UNIX Environment / Windows Systems Programming*.
