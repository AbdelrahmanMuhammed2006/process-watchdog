# Comprehensive Code & Logic Explanation Guide
## Oral Exam Preparation for Project 74: Process Restart Watchdog

> **Target Audience:** All team members presenting this project to the professor and teaching assistants.
> **Language:** English.
> **Purpose:** Detailed line-by-line and logic breakdown of every file, data structure, Windows API system call, and algorithm.

---

## Table of Contents
1. High-Level Architecture & Operating System Concepts
2. Windows API System Calls Used
3. File-by-File Line Breakdown & Logic
   - `src/logger.h` & `src/logger.c`
   - `src/config.h` & `src/config.c`
   - `src/process.h` & `src/process.c`
   - `src/backoff.h` & `src/backoff.c` (Bonus Algorithm #1)
   - `src/health.h` & `src/health.c` (Bonus Algorithm #2)
   - `src/resource_monitor.h` & `src/resource_monitor.c` (Bonus Algorithm #3)
   - `src/pipe_server.h` & `src/pipe_server.c` (IPC Subsystem)
   - `src/watchdog.h` & `src/watchdog.c` (Core Orchestrator & Circuit Breaker)
   - `src/main.c` (CLI Entry Point)
   - `src/gui/gui_pipe.*`, `gui_window.*`, `gui_main.c` (Win32 GUI)
4. Likely Oral Exam Questions & Model Answers

---

## 1. High-Level Architecture & Operating System Concepts

### What is a Watchdog / Process Supervisor?
In systems programming, a supervisor process is a parent process that launches one or more child worker processes and watches their execution. If a child process dies unexpectedly (e.g., due to a segmentation fault, access violation, abort, or uncaught exception), the supervisor detects this condition and respawns the child.

### Why do we need the Windows API directly?
In standard C (`stdlib.h`), `system()` or `popen()` blocks execution and hides process internals (like Process IDs, exit codes, and process handles). In Systems Programming, we must interact directly with the Operating System kernel using low-level Win32 APIs:
- Process creation: `CreateProcessA`
- Process synchronization: `WaitForSingleObject`
- Exit status: `GetExitCodeProcess`
- Process termination: `TerminateProcess`
- Inter-Process Communication (IPC): Named Pipes (`CreateNamedPipeA`, `ConnectNamedPipe`)

---

## 2. Windows API System Calls Breakdown

| Windows API Function | Header | Purpose in this Project |
|----------------------|--------|-------------------------|
| `CreateProcessA` | `<windows.h>` | Creates a new process and its primary thread. Returns process and thread handles and PID in `PROCESS_INFORMATION`. |
| `WaitForSingleObject` | `<windows.h>` | Waits until the specified object (process handle) enters the signaled state (process exits) or timeout expires. We use a 1000ms timeout so the watchdog loop doesn't block forever. |
| `GetExitCodeProcess` | `<windows.h>` | Retrieves the termination status of the child process. A code of `0` denotes normal exit; anything else is an abnormal crash. |
| `TerminateProcess` | `<windows.h>` | Forcefully stops the child process and all of its threads when the watchdog stops. |
| `CloseHandle` | `<windows.h>` | Closes open handles to kernel objects (`hProcess`, `hThread`, `hPipe`, `hEvent`). Essential to prevent kernel resource leaks! |
| `SetConsoleCtrlHandler` | `<windows.h>` | Registers an application-defined function (`console_ctrl_handler`) that handles console signals (`CTRL_C_EVENT`, `CTRL_BREAK_EVENT`, `CTRL_CLOSE_EVENT`). Allows clean shutdown. |
| `GetProcessTimes` | `<windows.h>` | Retrieves timing information for a process: creation time, exit time, kernel mode time, and user mode time. Used to calculate CPU percentage. |
| `GetProcessMemoryInfo` | `<psapi.h>` | Retrieves information about the memory usage of a process, specifically the `WorkingSetSize` (RAM in bytes). |
| `CreateNamedPipeA` | `<windows.h>` | Creates an instance of a named pipe for bidirectional communication between the watchdog daemon and the GUI. |
| `ConnectNamedPipe` | `<windows.h>` | Enables a named pipe server process to wait for a client process to connect. |
| `ioctlsocket` | `<winsock2.h>` | Sets socket modes (e.g., non-blocking I/O mode `FIONBIO`). |
| `select` | `<winsock2.h>` | Monitors multiple socket file descriptors with a timeout to verify if a TCP connection succeeded. |

---

## 3. File-by-File Line Breakdown & Logic

### 3.1 Logger Subsystem (`src/logger.h` & `src/logger.c`)
- **Structure:**
  - `g_log_file`: File pointer to `watchdog.log`.
  - `g_log_cs`: Win32 `CRITICAL_SECTION` object.
  - `g_initialized`: Flag indicating whether the logger has been set up.
- **Key Logic:**
  - `logger_init(filepath)`: Calls `InitializeCriticalSection(&g_log_cs)` to protect multithreaded logging, then opens the log file in append mode (`"a"`).
  - `logger_log(level, fmt, ...)`: Uses `GetLocalTime(&st)` to format `YYYY-MM-DD HH:MM:SS`. Uses `va_start` and `_vsnprintf` to format variable arguments. Enters the critical section (`EnterCriticalSection`), writes to both `g_log_file` (with `fflush`) and `printf` (stdout), then exits the critical section (`LeaveCriticalSection`).
  - `logger_close()`: Closes the file and deletes the critical section with `DeleteCriticalSection`.

### 3.2 Configuration Parser (`src/config.h` & `src/config.c`)
- **Structure:** `WatchdogConfig` contains all runtime settings.
- **Key Logic:**
  - `config_set_defaults`: Pre-populates default settings (10 max restarts, 1000ms delay, 30000ms max delay, "watchdog.log").
  - `config_load(filepath, cfg)`: Opens the file with `fopen`. Reads line-by-line with `fgets`.
  - Strips leading and trailing whitespace using `trim_whitespace`.
  - Skips empty lines and lines starting with `#`.
  - Finds the `=` separator with `strchr`. Splits the line into `key` and `value`.
  - Matches keys using `strcmp` and parses integers with `atoi`.

### 3.3 Process Management (`src/process.h` & `src/process.c`)
- **Structure:** `ManagedProcess` stores:
  - `HANDLE hProcess`: Kernel handle to child process.
  - `HANDLE hThread`: Kernel handle to child primary thread.
  - `DWORD pid`: Child Process ID.
  - `int running`: Boolean flag (1=running, 0=stopped).
- **Key Logic:**
  - `process_start`: Sets up `STARTUPINFOA` and `PROCESS_INFORMATION`. Combines command and args into `cmdline`. Calls `CreateProcessA(NULL, cmdline, ...)`. Stores `pi.hProcess`, `pi.hThread`, `pi.dwProcessId`, and sets `running = 1`.
  - `process_wait`: Calls `WaitForSingleObject(proc->hProcess, timeout_ms)`.
    - If `WAIT_OBJECT_0` is returned: Child has terminated! Queries `GetExitCodeProcess`, closes handles with `CloseHandle`, sets handles to `NULL`, sets `running = 0`, and returns `0`.
    - If `WAIT_TIMEOUT` is returned: Child is still executing. Returns `1`.
  - `process_terminate`: Calls `TerminateProcess(proc->hProcess, 1)`, waits up to 5000ms, closes handles, sets `running = 0`.

### 3.4 Exponential Backoff with Decorrelated Jitter (`src/backoff.h` & `src/backoff.c`) — [BONUS ALGORITHM]
- **Why this algorithm?**
  When a process fails due to external issues (e.g., database unavailable, port collision), restarting it instantly in a tight loop burns 100% CPU and floods log files.
  Standard exponential backoff multiplies delay by 2 each attempt:
  $$D_n = \text{base} \times 2^n$$
  However, in distributed systems or multi-worker systems, if multiple workers crash at the same time, pure exponential backoff causes them to restart at the exact same moment (the "Thundering Herd" problem).
  **Decorrelated Jitter** adds a randomized interval ($0$ to $\frac{D_n}{2}$) to spread out restarts:
  $$\text{Delay} = \min(\text{base} \cdot 2^{\text{attempt}}, \text{max\_delay}) + \text{rand}() \pmod{\frac{\text{Delay}}{2} + 1}$$
- **Key Logic:**
  - `backoff_init`: Sets base delay and max delay. Seeds the random number generator using `srand(GetTickCount())`.
  - `backoff_next_delay`: Calculates exponential delay, adds jitter, increments `attempt`, returns total delay in milliseconds.
  - `backoff_reset`: Resets `attempt = 0` when the process runs stably.

### 3.5 Health Check Probes (`src/health.h` & `src/health.c`) — [BONUS ALGORITHM]
- **Why this algorithm?**
  A process might NOT crash, but instead enter an infinite loop or deadlock (hang). From the OS perspective, the process is still "running", but it is completely unresponsive.
- **Key Logic:**
  - Initiates Winsock with `WSAStartup(MAKEWORD(2, 2), &wsa)`.
  - Creates a stream socket: `socket(AF_INET, SOCK_STREAM, IPPROTO_TCP)`.
  - Puts the socket into non-blocking mode: `ioctlsocket(sock, FIONBIO, &mode)`.
  - Calls `connect()`. Since it is non-blocking, it returns immediately without freezing the watchdog.
  - Uses `select()` with `writefds` and `exceptfds` and a timeout struct.
  - If `FD_ISSET(sock, &writefds)` is true, the 3-way TCP handshake succeeded and the service is healthy!
  - Always cleans up with `closesocket` and `WSACleanup`.

### 3.6 Resource Monitor (`src/resource_monitor.h` & `src/resource_monitor.c`) — [BONUS ALGORITHM]
- **CPU Measurement:**
  - `GetProcessTimes(hProcess, &creation, &exit, &kernel, &user)` returns 64-bit `FILETIME` values in 100-nanosecond intervals.
  - We calculate:
    $$\Delta \text{Kernel} = \text{Kernel}_{\text{now}} - \text{Kernel}_{\text{prev}}$$
    $$\Delta \text{User} = \text{User}_{\text{now}} - \text{User}_{\text{prev}}$$
    $$\Delta \text{Wall} = \text{Wall}_{\text{now}} - \text{Wall}_{\text{prev}}$$
    $$\text{CPU \%} = \frac{\Delta \text{Kernel} + \Delta \text{User}}{\Delta \text{Wall}} \times 100.0$$
- **Memory Measurement:**
  - Uses `GetProcessMemoryInfo` from `psapi.h`.
  - Reads `PROCESS_MEMORY_COUNTERS.WorkingSetSize` (physical RAM occupied by the process).
  - Converts bytes to megabytes by dividing by $(1024 \times 1024)$.

### 3.7 Circuit Breaker & Crash Rate Limiting (`src/watchdog.c`) — [BONUS ALGORITHM]
- **The Concept:**
  Inspired by electrical circuit breakers and the Netflix Hystrix design pattern.
  If a child process crashes more than $N$ times within $W$ seconds, the circuit breaker "trips" (opens), halting all further restarts to protect the machine from infinite reboot loops.
- **The Data Structure:**
  - Circular array of `FILETIME last_crash_times[100]`.
  - `crash_time_index` increments on each crash.
- **The Algorithm:**
  - On each crash, record current time in `last_crash_times[crash_time_index % 100]`.
  - Convert `FILETIME` to milliseconds.
  - Loop through recent entries. If `(now_ms - crash_ms) <= window_ms`, increment `count`.
  - If `count >= max_crashes_in_window`, trip the breaker and terminate!

### 3.8 Named Pipe IPC Subsystem (`src/pipe_server.c` & `src/gui/gui_pipe.c`)
- **Pipe Name:** `\\.\pipe\WatchdogControlPipe`
- **Why Named Pipes?**
  Windows Named Pipes provide kernel-managed, high-throughput, bidirectional IPC between processes on the same machine.
- **Asynchronous / Overlapped I/O:**
  The server creates the pipe with `FILE_FLAG_OVERLAPPED`. When waiting for a connection or reading commands, an event handle (`ol.hEvent`) is used with `WaitForSingleObject` with short timeouts (50ms). This ensures the watchdog supervision loop never blocks waiting for the GUI!
- **Data Wire Format:**
  Pipe-delimited string:
  `Command|PID|RunningStatus|RestartCount|LastExitCode|LastRestartTime|CPU%|MemoryMB|LogTail`

### 3.9 Main Watchdog Loop (`src/watchdog.c`)
- **Outer Loop:** `while (wd->running)`
  - Spawns child process via `process_start`.
  - Sets up state and updates status.
  - **Inner Supervision Loop:** `while (wd->running)`
    - Calls `process_wait(&wd->child, 1000, &exit_code)` (1-second tick).
    - If exited:
      - Checks if exit code is 0 and `restart_on_normal_exit == 0`: if so, exits cleanly.
      - If non-zero crash: records crash timestamp, checks circuit breaker, increments restart count.
      - Calculates exponential backoff delay with jitter.
      - Sleeps for the delay interval, then breaks inner loop to respawn in the outer loop.
    - If still running:
      - Runs TCP health probe (if enabled).
      - Collects CPU and Memory metrics (if enabled).
      - Checks and handles incoming Named Pipe IPC commands (`STATUS`, `STOP`, `RESTART`).
- **Signal Handling:**
  `SetConsoleCtrlHandler(console_ctrl_handler, TRUE)` catches `Ctrl+C`. The handler sets `g_watchdog_instance->running = 0`, allowing the loop to terminate child processes gracefully and close all handles.

### 3.10 Win32 Graphical User Interface (`src/gui/`)
- Written in pure C using standard Windows User32/GDI32 libraries (no external frameworks like Qt or Electron).
- Implements a standard Windows message loop (`GetMessage`, `TranslateMessage`, `DispatchMessage`).
- Sets a 1000ms Windows Timer (`SetTimer(hwnd, IDC_TIMER_REFRESH, 1000, NULL)`).
- On each `WM_TIMER` tick:
  - Connects to the watchdog's named pipe.
  - Requests `STATUS`.
  - Parses pipe-delimited tokens using `strtok_s`.
  - Updates text boxes with `SetWindowTextA`.
  - Appends recent log records to the `LISTBOX` using `LB_ADDSTRING` and scrolls to bottom with `LB_SETTOPINDEX`.
  - Closes the pipe handle.

---

## 4. Likely Oral Exam Questions & Model Answers

### Q1: Why did you write this in C instead of Python or Go?
**Answer:** C is the fundamental language of Systems Programming. It allows direct, unmediated access to operating system kernel primitives, process control structures, Win32 API functions (`CreateProcess`, `WaitForSingleObject`), and memory management with zero runtime overhead or garbage collection pauses.

### Q2: What is the difference between normal termination and abnormal termination?
**Answer:** In operating systems conventions, an exit status code of `0` signifies that the program completed its task successfully and exited voluntarily (`exit(0)` or returning 0 from `main`). Any non-zero exit code (e.g. `1`, `42`, or `0xC0000005` for access violations) represents an abnormal exit, unhandled error, or crash. Our watchdog inspects this exit code using `GetExitCodeProcess`. If the exit code is 0 and normal exit restarts are disabled, it stops cleanly; otherwise, it detects abnormal termination and initiates recovery.

### Q3: How does your watchdog avoid blocking the entire system while waiting for the child?
**Answer:** Instead of calling a blocking wait like `WaitForSingleObject(proc, INFINITE)`, we call `WaitForSingleObject(proc, 1000)` with a 1-second timeout. If the child hasn't finished, it returns `WAIT_TIMEOUT`. This allows the watchdog to execute periodic tasks during each cycle: performing health check probes, monitoring CPU and RAM usage, and servicing IPC commands from the GUI over the named pipe.

### Q4: Explain the bonus algorithms you implemented.
**Answer:** We implemented four research-backed algorithms:
1. **Exponential Backoff with Decorrelated Jitter:** Rather than retrying immediately, restart delays increase exponentially ($base \times 2^{attempt}$) clamped at a maximum ceiling, with random jitter added to prevent the thundering herd problem.
2. **Circuit Breaker / Sliding Window Crash Rate Limiter:** We maintain a circular buffer of the last 100 crash timestamps. If more than $M$ crashes occur within a sliding time window of $W$ seconds, the circuit trips to protect the host from resource exhaustion.
3. **Non-blocking TCP Health Probes:** Uses asynchronous Winsock2 sockets and `select()` to check if a service is actively listening on its port without freezing the watchdog.
4. **Real-time CPU and Memory Telemetry:** Samples kernel and user times via `GetProcessTimes` to compute exact CPU usage percentages, and reads `WorkingSetSize` from `psapi.h` for physical RAM consumption.

### Q5: How does the GUI communicate with the watchdog daemon?
**Answer:** They communicate using a Windows Named Pipe (`\\.\pipe\WatchdogControlPipe`). The watchdog runs an asynchronous named pipe server with overlapped I/O. The GUI connects as a client once every second, requests the current status, receives a pipe-delimited state string, updates its visual controls, and disconnects. The GUI can also transmit control commands like `STOP` and `RESTART`.

### Q6: Why are there no comments in the C source files?
**Answer:** Per the professor's explicit instructions, all code was written cleanly and descriptively without inline comments. Every function, variable, and struct has explicit, readable naming, and full architectural documentation and logic explanations are provided in accompanying project documentation.
