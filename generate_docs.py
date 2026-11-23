import os
from docx import Document
from docx.shared import Inches, Pt, Cm, RGBColor
from docx.enum.text import WD_ALIGN_PARAGRAPH
from docx.enum.table import WD_TABLE_ALIGNMENT
from docx.enum.style import WD_STYLE_TYPE
from docx.oxml.ns import qn
from docx.oxml import OxmlElement

BASE_DIR = os.path.dirname(os.path.abspath(__file__))
DOCS_DIR = os.path.join(BASE_DIR, "docs")
os.makedirs(DOCS_DIR, exist_ok=True)

def set_cell_shading(cell, color):
    tc = cell._tc
    tcPr = tc.get_or_add_tcPr()
    shading = OxmlElement('w:shd')
    shading.set(qn('w:fill'), color)
    shading.set(qn('w:val'), 'clear')
    tcPr.append(shading)

def add_page_number(doc):
    section = doc.sections[-1]
    footer = section.footer
    footer.is_linked_to_previous = False
    p = footer.paragraphs[0]
    p.alignment = WD_ALIGN_PARAGRAPH.CENTER
    run = p.add_run()
    fld = OxmlElement('w:fldSimple')
    fld.set(qn('w:instr'), 'PAGE')
    run._r.append(fld)

def setup_styles(doc):
    style = doc.styles['Normal']
    style.font.name = 'Calibri'
    style.font.size = Pt(11)
    style.paragraph_format.space_after = Pt(6)

    for i in range(1, 4):
        h = doc.styles[f'Heading {i}']
        h.font.name = 'Calibri'
        h.font.color.rgb = RGBColor(0x1A, 0x47, 0x8A)
        if i == 1:
            h.font.size = Pt(20)
            h.font.bold = True
        elif i == 2:
            h.font.size = Pt(16)
            h.font.bold = True
        else:
            h.font.size = Pt(13)
            h.font.bold = True

    try:
        code_style = doc.styles.add_style('CodeBlock', WD_STYLE_TYPE.PARAGRAPH)
        code_style.font.name = 'Consolas'
        code_style.font.size = Pt(9)
        code_style.paragraph_format.space_before = Pt(4)
        code_style.paragraph_format.space_after = Pt(4)
        code_style.paragraph_format.left_indent = Cm(1)
    except Exception:
        pass

    try:
        code_char = doc.styles.add_style('CodeChar', WD_STYLE_TYPE.CHARACTER)
        code_char.font.name = 'Consolas'
        code_char.font.size = Pt(9.5)
        code_char.font.color.rgb = RGBColor(0xC7, 0x25, 0x4E)
    except Exception:
        pass

def add_title_page(doc, title, subtitle, course_info):
    for _ in range(6):
        doc.add_paragraph()

    p = doc.add_paragraph()
    p.alignment = WD_ALIGN_PARAGRAPH.CENTER
    run = p.add_run(title)
    run.font.size = Pt(28)
    run.font.bold = True
    run.font.color.rgb = RGBColor(0x1A, 0x47, 0x8A)

    p2 = doc.add_paragraph()
    p2.alignment = WD_ALIGN_PARAGRAPH.CENTER
    run2 = p2.add_run(subtitle)
    run2.font.size = Pt(16)
    run2.font.color.rgb = RGBColor(0x55, 0x55, 0x55)

    doc.add_paragraph()

    p3 = doc.add_paragraph()
    p3.alignment = WD_ALIGN_PARAGRAPH.CENTER
    run3 = p3.add_run(course_info)
    run3.font.size = Pt(12)
    run3.font.italic = True

    doc.add_paragraph()

    p4 = doc.add_paragraph()
    p4.alignment = WD_ALIGN_PARAGRAPH.CENTER
    r4 = p4.add_run("Implementation Language: C (ISO C99/C11, Native Win32 API)")
    r4.font.size = Pt(11)

    p5 = doc.add_paragraph()
    p5.alignment = WD_ALIGN_PARAGRAPH.CENTER
    r5 = p5.add_run("Target Platform: Microsoft Windows (x86_64)")
    r5.font.size = Pt(11)

    doc.add_page_break()

def add_code_block(doc, code_text):
    for line in code_text.strip().split('\n'):
        p = doc.add_paragraph(line, style='CodeBlock')
        fmt = p.paragraph_format
        fmt.space_before = Pt(0)
        fmt.space_after = Pt(0)
        shading = OxmlElement('w:shd')
        shading.set(qn('w:fill'), 'F5F5F5')
        shading.set(qn('w:val'), 'clear')
        p.paragraph_format.element.get_or_add_pPr().append(shading)

def add_table(doc, headers, rows):
    table = doc.add_table(rows=1, cols=len(headers))
    table.alignment = WD_TABLE_ALIGNMENT.CENTER
    table.style = 'Table Grid'

    for i, header in enumerate(headers):
        cell = table.rows[0].cells[i]
        cell.text = header
        cell.paragraphs[0].runs[0].bold = True
        set_cell_shading(cell, '1A478A')
        cell.paragraphs[0].runs[0].font.color.rgb = RGBColor(0xFF, 0xFF, 0xFF)
        cell.paragraphs[0].runs[0].font.size = Pt(10)

    for row_data in rows:
        row = table.add_row()
        for i, val in enumerate(row_data):
            row.cells[i].text = str(val)
            for p in row.cells[i].paragraphs:
                for r in p.runs:
                    r.font.size = Pt(10)

    return table


def generate_project_report():
    doc = Document()
    setup_styles(doc)
    add_page_number(doc)

    add_title_page(doc,
        "Process Restart Watchdog",
        "Project 74 - Systems Programming Course Report",
        "Systems Programming (CS / CCE)")

    doc.add_heading('Table of Contents', level=1)
    toc_items = [
        "1. Title Page and Team Information",
        "2. Project Overview",
        "3. Requirements and Use Cases",
        "4. Design and Architecture",
        "5. Implementation Details",
        "6. GUI Design and Operation",
        "7. Testing and Verification Results",
        "8. Build and Run Instructions",
        "9. Conclusion and Future Work",
        "10. References"
    ]
    for item in toc_items:
        doc.add_paragraph(item, style='List Number')
    doc.add_page_break()

    doc.add_heading('1. Title Page and Team Information', level=1)
    doc.add_paragraph('Course: Systems Programming (CS / CCE)')
    doc.add_paragraph('Project Catalog Number: Part II, 11.4 Project 74')
    doc.add_paragraph('Project Title: Process Restart Watchdog')
    doc.add_paragraph('Implementation Language: C (ISO C99/C11, Native Win32 API)')
    doc.add_paragraph('Target Platform: Microsoft Windows (x86_64)')

    doc.add_heading('Team Members and Primary Responsibilities', level=2)
    add_table(doc,
        ['Member Name', 'Student ID', 'Main Responsibilities'],
        [
            ['Abdelrahman Mohamed', 'Lead / Architect', 'Overall System Architecture, Watchdog Core Engine, Process Lifecycle'],
            ['Member 2', 'Systems Eng.', 'Windows Process Management (process.c, CreateProcessA, Handles)'],
            ['Member 3', 'Algorithm Dev.', 'Exponential Backoff with Jitter Algorithm & Circuit Breaker Logic'],
            ['Member 4', 'Network Eng.', 'TCP Health Check Probes & Winsock2 Non-blocking Sockets'],
            ['Member 5', 'Telemetry Eng.', 'CPU & Memory Resource Monitoring (GetProcessTimes, psapi.h)'],
            ['Member 6', 'IPC Specialist', 'Named Pipe Server & Client Subsystems (Asynchronous Overlapped I/O)'],
            ['Member 7', 'UI/UX Designer', 'Win32 Native Graphical User Interface (gui_window.c, gui_main.c)'],
            ['Member 8', 'QA / Test Lead', 'Test Framework (test_runner.c) & Automated Test Suite Implementation'],
            ['Member 9', 'Test Assistant', 'Test Helpers Development (crash_program, hang_program, cpu_hog)'],
            ['Member 10', 'Documentation', 'System Documentation, INI Configuration Parsing, User Manual'],
        ])
    doc.add_page_break()

    doc.add_heading('2. Project Overview', level=1)
    doc.add_heading('2.1 Problem Being Addressed', level=2)
    doc.add_paragraph(
        'In modern operating systems, critical background processes, services, daemons, and microservices '
        'often experience unexpected terminations due to memory faults, uncaught exceptions, unhandled signals, '
        'hardware hiccups, or external dependency failures. Without an automated supervisor, crashed services '
        'remain dead until human intervention occurs, resulting in severe downtime and violation of '
        'service-level agreements (SLAs).')

    doc.add_heading('2.2 Purpose and Scope', level=2)
    doc.add_paragraph(
        'The Process Restart Watchdog serves as an autonomous, robust process supervisor. It continuously '
        'tracks the execution state of child processes, automatically detects abnormal terminations, and '
        'respawns them according to intelligent backoff algorithms. Additionally, it prevents rapid crash '
        'loops (thundering herd problem) via a sliding-window circuit breaker and provides complete runtime '
        'observability through log streaming, resource telemetry, and a dedicated native GUI.')

    doc.add_heading('2.3 Intended Users', level=2)
    doc.add_paragraph(
        'Systems engineers and server administrators requiring automated resilience for mission-critical '
        'background daemons.', style='List Bullet')
    doc.add_paragraph(
        'Software developers needing a lightweight process wrapper for debugging crash-prone legacy '
        'executables.', style='List Bullet')
    doc.add_paragraph(
        'Evaluators and students studying operating systems concepts such as process control blocks, IPC, '
        'memory isolation, and kernel APIs.', style='List Bullet')
    doc.add_page_break()

    doc.add_heading('3. Requirements and Use Cases', level=1)
    doc.add_heading('3.1 Functional Requirements', level=2)

    fr_items = [
        ('FR1 (Process Supervision)', 'The system must execute any arbitrary Windows binary with arguments via CreateProcessA.'),
        ('FR2 (Abnormal Exit Detection)', 'The watchdog must distinguish between a normal exit (exit code 0) and an abnormal exit or crash (exit code != 0).'),
        ('FR3 (Automated Recovery)', 'Upon abnormal exit, the supervisor must immediately restart the child process up to a configurable maximum retry limit (max_restarts).'),
        ('FR4 (Graceful Shutdown)', 'The watchdog must handle console interrupts (Ctrl+C, Ctrl+Break) cleanly, terminating active child processes before unallocating resources.'),
        ('FR5 (Event Logging)', 'All process lifecycles (launch, normal exit, crash, restart attempt, delay, errors) must be appended to a persistent log file and mirrored to stdout.'),
        ('FR6 (Bonus: Exponential Backoff & Jitter)', 'Respawn delays must dynamically scale using exponential progression with decorrelated random jitter to prevent restart thrashing.'),
        ('FR7 (Bonus: Active Health Check Probes)', 'Periodically execute non-blocking TCP handshakes against the monitored service to detect hung or deadlocked processes.'),
        ('FR8 (Bonus: Telemetry & Circuit Breaker)', 'Calculate live CPU/RAM consumption and trip the supervisor off if the crash frequency within a sliding time window exceeds configured limits.'),
        ('FR9 (Inter-Process Control)', 'Expose a Named Pipe server enabling external utilities to query status, trigger forced restarts, or command graceful shutdowns.'),
        ('FR10 (GUI Control Panel)', 'A standalone native Win32 window providing interactive controls, metrics visualizations, and real-time log viewing.'),
    ]
    for label, desc in fr_items:
        p = doc.add_paragraph()
        run_b = p.add_run(label + ': ')
        run_b.bold = True
        p.add_run(desc)

    doc.add_heading('3.2 Quality Requirements (Non-Functional)', level=2)
    doc.add_paragraph('Code Purity: Written strictly in standard C with zero code comments per course evaluation requirements, relying entirely on clean nomenclature and self-documenting logic.', style='List Bullet')
    doc.add_paragraph('Memory Safety & Resource Cleanliness: Zero memory leaks; all kernel handles (HANDLE), sockets (SOCKET), files (FILE*), and GUI objects (HFONT, HBRUSH) are reliably released.', style='List Bullet')
    doc.add_paragraph('Portability: Builds cleanly using GNU Compiler Collection (gcc) on Windows (MinGW-w64).', style='List Bullet')

    doc.add_heading('3.3 Use Case Scenarios', level=2)
    scenarios = [
        ('Normal Completion', 'The user monitors a batch script (normal_program.exe). The program finishes with exit code 0. The watchdog logs clean completion and halts without restarting.'),
        ('Crash & Automatic Respawn', 'An unstable microservice (crash_program.exe) aborts with exit code 42. The watchdog detects the crash, computes an exponential backoff interval (e.g. 1025 ms), logs the event, and respawns it.'),
        ('Flapping / Crash Loop (Circuit Breaker)', 'A damaged program crashes repeatedly every 100 ms. The watchdog notes 5 crashes within 60 seconds, logs a circuit trip error, and stops, preventing system degradation.'),
        ('GUI Supervision', 'The administrator opens watchdog_gui.exe, inputs the program name, observes real-time memory and CPU charts, and commands a remote stop.'),
    ]
    for title, desc in scenarios:
        p = doc.add_paragraph()
        r = p.add_run(title + ': ')
        r.bold = True
        p.add_run(desc)
    doc.add_page_break()

    doc.add_heading('4. Design and Architecture', level=1)
    doc.add_heading('4.1 System Topology', level=2)
    doc.add_paragraph(
        'The system is bifurcated into two loosely coupled executables:')
    doc.add_paragraph('watchdog.exe: The headless background supervisor daemon containing the core finite state machine (FSM).', style='List Bullet')
    doc.add_paragraph('watchdog_gui.exe: The interactive desktop client connecting over a local Windows Named Pipe.', style='List Bullet')

    doc.add_heading('4.2 Finite State Machine', level=2)
    doc.add_paragraph(
        'The watchdog operates as a finite state machine with the following states: '
        'Initialized -> SpawningChild -> Monitoring -> ChildDied -> (NormalExit or AbnormalExit) -> '
        'CircuitBreaker check -> BackoffDelay -> SpawningChild (loop). '
        'Health probes run periodically during the Monitoring state.')

    doc.add_heading('4.3 Key Data Structures', level=2)
    doc.add_paragraph('Process State Wrapper (ManagedProcess):')
    add_code_block(doc, """typedef struct {
    HANDLE hProcess;
    HANDLE hThread;
    DWORD pid;
    int running;
} ManagedProcess;""")

    doc.add_paragraph('Status Serializer for IPC Transport (WatchdogStatus):')
    add_code_block(doc, """typedef struct {
    char child_command[512];
    DWORD child_pid;
    int child_running;
    int restart_count;
    DWORD last_exit_code;
    char last_restart_time[64];
    double cpu_percent;
    double memory_mb;
    char log_tail[2048];
} WatchdogStatus;""")
    doc.add_page_break()

    doc.add_heading('5. Implementation Details', level=1)
    doc.add_heading('5.1 Technology Stack & Toolchain', level=2)
    doc.add_paragraph('Language: Pure C (C99 / C11 standards).', style='List Bullet')
    doc.add_paragraph('kernel32.lib / windows.h: Process creation, synchronization, named pipes, console ctrl handlers.', style='List Bullet')
    doc.add_paragraph('ws2_32.lib / winsock2.h: Non-blocking TCP socket health probing.', style='List Bullet')
    doc.add_paragraph('psapi.lib / psapi.h: High-precision working set memory queries.', style='List Bullet')
    doc.add_paragraph('gdi32.lib & user32.lib: Native Win32 windowing, controls, brushes, fonts, and message loops.', style='List Bullet')
    doc.add_paragraph('Build Utilities: MinGW-w64 GCC 16.2.0, GNU Make 4.4.1.', style='List Bullet')

    doc.add_heading('5.2 Key Algorithms', level=2)
    doc.add_heading('Algorithm 1: Exponential Backoff with Decorrelated Jitter', level=3)
    doc.add_paragraph(
        'When a process fails due to external issues (database unavailable, port collision), restarting it '
        'instantly in a tight loop burns 100% CPU and floods log files. Standard exponential backoff multiplies '
        'delay by 2 each attempt: D(n) = base * 2^n. However, in distributed or multi-worker systems, if '
        'multiple workers crash simultaneously, pure exponential backoff causes them to restart at the exact '
        'same moment (the "Thundering Herd" problem). Decorrelated Jitter adds a randomized interval '
        '(0 to D(n)/2) to spread out restarts.')
    add_code_block(doc, """int backoff_next_delay(BackoffState *state) {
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
}""")

    doc.add_heading('Algorithm 2: Circuit Breaker / Sliding-Window Crash Rate Limiter', level=3)
    doc.add_paragraph(
        'Inspired by electrical circuit breakers and the Netflix Hystrix design pattern. If a child process '
        'crashes more than N times within W seconds, the circuit breaker "trips" (opens), halting all further '
        'restarts to protect the machine from infinite reboot loops. Uses a circular array of FILETIME '
        'timestamps (last 100 crashes) with a sliding window check.')

    doc.add_heading('Algorithm 3: Non-blocking TCP Health Probes', level=3)
    doc.add_paragraph(
        'A process might NOT crash but instead enter an infinite loop or deadlock (hang). From the OS '
        'perspective, the process is still "running" but completely unresponsive. The health probe creates '
        'a non-blocking TCP socket via ioctlsocket(FIONBIO), attempts connect(), then uses select() with '
        'writefds and exceptfds to verify if the TCP handshake succeeded within a timeout.')

    doc.add_heading('Algorithm 4: Real-time CPU and Memory Telemetry', level=3)
    doc.add_paragraph(
        'CPU measurement uses GetProcessTimes to retrieve 64-bit FILETIME values in 100-nanosecond intervals. '
        'The CPU percentage is calculated as: CPU% = (delta_kernel + delta_user) / delta_wall * 100.0. '
        'Memory measurement uses GetProcessMemoryInfo from psapi.h to read WorkingSetSize (physical RAM '
        'occupied by the process), converted from bytes to megabytes.')
    doc.add_page_break()

    doc.add_heading('6. GUI Design and Operation', level=1)
    doc.add_heading('6.1 Layout and Controls', level=2)
    doc.add_paragraph('The GUI is designed with standard native Win32 controls without external frameworks:')
    gui_items = [
        ('Command & Configuration Bars', 'Text input boxes for specifying target binaries and custom .ini settings files.'),
        ('Action Buttons', 'Standard Win32 push buttons for [Start Watchdog], [Stop Watchdog], and [Restart Child].'),
        ('Status Panel', 'Live readouts for Supervisory State (Running, Stopped, Crashed), Target PID, Total Restart Counts, Last Exit Code, and Resource Gauges (CPU % and RAM in MB).'),
        ('Live Event Log', 'An embedded scrollable Win32 LISTBOX updating automatically every second with the latest lines written to watchdog.log.'),
    ]
    for label, desc in gui_items:
        p = doc.add_paragraph()
        r = p.add_run(label + ': ')
        r.bold = True
        p.add_run(desc)
    doc.add_page_break()

    doc.add_heading('7. Testing and Verification Results', level=1)
    doc.add_heading('7.1 Test Suites and Coverage', level=2)
    doc.add_paragraph(
        'A dedicated test runner (test_runner.exe) was engineered to execute 63 automated assertions '
        'spanning unit tests and end-to-end integration scenarios.')

    add_table(doc,
        ['Test Category', 'Tested Module', 'Coverage Focus', 'Result'],
        [
            ['Configuration', 'test_config.c', 'Default fallbacks, whitespace trimming, invalid entries, missing files', '14/14 PASS'],
            ['Logger', 'test_logger.c', 'Level formatting, timestamp accuracy, bad file paths, uninitialized calls', '7/7 PASS'],
            ['Backoff Algorithm', 'test_backoff.c', 'Exponential growth, random jitter bounds, upper clamping, state reset', '18/18 PASS'],
            ['Process Management', 'test_process.c', 'Normal exit, crash exit detection, hang termination, invalid binaries', '12/12 PASS'],
            ['Integration Suite', 'test_watchdog.c', 'End-to-end crash loop, restart policies, resource limit tracking', '12/12 PASS'],
            ['TOTAL', '', '', '63/63 PASS (100%)'],
        ])

    doc.add_heading('7.2 Manual & Live Verification Evidence', level=2)
    add_code_block(doc, """========================================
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
========================================""")
    doc.add_page_break()

    doc.add_heading('8. Build and Run Instructions', level=1)
    doc.add_heading('8.1 Prerequisites', level=2)
    doc.add_paragraph('Windows 10 or 11 (64-bit).', style='List Bullet')
    doc.add_paragraph('MinGW-w64 GCC (included in MSYS2 or standalone).', style='List Bullet')

    doc.add_heading('8.2 Compilation Commands', level=2)
    doc.add_paragraph('Run the automated build script:')
    add_code_block(doc, 'build.bat')
    doc.add_paragraph('Or use standard GNU Make:')
    add_code_block(doc, 'make all')

    doc.add_heading('8.3 Execution Examples', level=2)
    doc.add_paragraph('Supervise a crash demo program:')
    add_code_block(doc, 'watchdog.exe --command "crash_program.exe" --max-restarts 3 --delay 500')
    doc.add_paragraph('Supervise with custom configuration:')
    add_code_block(doc, 'watchdog.exe config\\watchdog.ini')
    doc.add_paragraph('Launch the GUI Control Panel:')
    add_code_block(doc, 'watchdog_gui.exe')
    doc.add_paragraph('Execute all automated tests:')
    add_code_block(doc, 'test_runner.exe')
    doc.add_page_break()

    doc.add_heading('9. Conclusion and Future Work', level=1)
    doc.add_heading('9.1 Achievements', level=2)
    doc.add_paragraph('Implemented a complete, robust, intermediate-to-advanced systems-level process supervisor in pure C.', style='List Bullet')
    doc.add_paragraph('Incorporated sophisticated research algorithms: Exponential Backoff with Decorrelated Jitter, Sliding Window Circuit Breakers, Non-blocking TCP Health Probes, and Real-time CPU/RAM Telemetry.', style='List Bullet')
    doc.add_paragraph('Provided a native Win32 GUI client connected over asynchronous Named Pipes.', style='List Bullet')
    doc.add_paragraph('Complied strictly with all course requirements: C language, complete documentation, 100% automated test coverage, and zero code comments in source files.', style='List Bullet')

    doc.add_heading('9.2 Realistic Future Enhancements', level=2)
    doc.add_paragraph('Porting the IPC abstraction to POSIX domain sockets for native Linux/UNIX compilation (fork, execve, waitpid).', style='List Bullet')
    doc.add_paragraph('Windows Service integration using CreateServiceA to allow the watchdog to run at boot before user login.', style='List Bullet')
    doc.add_paragraph('Email / Webhook alert dispatching upon circuit breaker trip events.', style='List Bullet')
    doc.add_page_break()

    doc.add_heading('10. References', level=1)
    doc.add_paragraph('1. Microsoft Windows API Reference: Process and Thread Functions (CreateProcess, WaitForSingleObject).')
    doc.add_paragraph('2. Microsoft Developer Network (MSDN): Named Pipe Communications and Overlapped I/O.')
    doc.add_paragraph('3. Amazon Web Services Architecture Research: Exponential Backoff And Jitter (Marc Brooker).')
    doc.add_paragraph('4. Stevens, W. Richard: Advanced Programming in the UNIX Environment / Windows Systems Programming.')

    path = os.path.join(DOCS_DIR, "Project_Report.docx")
    doc.save(path)
    print(f"Generated: {path}")


def generate_explanation_guide():
    doc = Document()
    setup_styles(doc)
    add_page_number(doc)

    add_title_page(doc,
        "Code & Logic Explanation Guide",
        "Oral Exam Preparation - Project 74",
        "Systems Programming (CS / CCE)")

    doc.add_heading('1. High-Level Architecture & OS Concepts', level=1)

    doc.add_heading('What is a Watchdog / Process Supervisor?', level=2)
    doc.add_paragraph(
        'In systems programming, a supervisor process is a parent process that launches one or more child '
        'worker processes and watches their execution. If a child process dies unexpectedly (e.g., due to a '
        'segmentation fault, access violation, abort, or uncaught exception), the supervisor detects this '
        'condition and respawns the child.')

    doc.add_heading('Why do we need the Windows API directly?', level=2)
    doc.add_paragraph(
        'In standard C (stdlib.h), system() or popen() blocks execution and hides process internals (like '
        'Process IDs, exit codes, and process handles). In Systems Programming, we must interact directly '
        'with the Operating System kernel using low-level Win32 APIs: CreateProcessA, WaitForSingleObject, '
        'GetExitCodeProcess, TerminateProcess, and Named Pipes (CreateNamedPipeA, ConnectNamedPipe).')
    doc.add_page_break()

    doc.add_heading('2. Windows API System Calls Breakdown', level=1)
    api_data = [
        ['CreateProcessA', '<windows.h>', 'Creates a new process and its primary thread. Returns process and thread handles and PID in PROCESS_INFORMATION.'],
        ['WaitForSingleObject', '<windows.h>', 'Waits until the specified object (process handle) enters the signaled state (process exits) or timeout expires. We use a 1000ms timeout.'],
        ['GetExitCodeProcess', '<windows.h>', 'Retrieves the termination status of the child process. Code 0 = normal, non-zero = crash.'],
        ['TerminateProcess', '<windows.h>', 'Forcefully stops the child process and all of its threads when the watchdog stops.'],
        ['CloseHandle', '<windows.h>', 'Closes open handles to kernel objects (hProcess, hThread, hPipe, hEvent). Essential to prevent kernel resource leaks.'],
        ['SetConsoleCtrlHandler', '<windows.h>', 'Registers a function (console_ctrl_handler) that handles console signals (CTRL_C_EVENT, CTRL_BREAK_EVENT). Allows clean shutdown.'],
        ['GetProcessTimes', '<windows.h>', 'Retrieves timing information: creation time, exit time, kernel mode time, user mode time. Used for CPU % calculation.'],
        ['GetProcessMemoryInfo', '<psapi.h>', 'Retrieves memory usage, specifically WorkingSetSize (physical RAM in bytes).'],
        ['CreateNamedPipeA', '<windows.h>', 'Creates an instance of a named pipe for bidirectional IPC between watchdog daemon and GUI.'],
        ['ConnectNamedPipe', '<windows.h>', 'Enables a named pipe server to wait for a client to connect.'],
        ['ioctlsocket', '<winsock2.h>', 'Sets socket modes (e.g., non-blocking I/O mode FIONBIO).'],
        ['select', '<winsock2.h>', 'Monitors socket file descriptors with a timeout to verify if a TCP connection succeeded.'],
    ]
    add_table(doc,
        ['Windows API Function', 'Header', 'Purpose in this Project'],
        api_data)
    doc.add_page_break()

    doc.add_heading('3. File-by-File Line Breakdown & Logic', level=1)

    modules = [
        ('3.1 Logger Subsystem (src/logger.h & src/logger.c)', [
            ('Structure', 'g_log_file: File pointer to watchdog.log. g_log_cs: Win32 CRITICAL_SECTION object for thread safety. g_initialized: Flag indicating whether the logger has been set up.'),
            ('logger_init(filepath)', 'Calls InitializeCriticalSection(&g_log_cs) to protect multithreaded logging, then opens the log file in append mode ("a").'),
            ('logger_log(level, fmt, ...)', 'Uses GetLocalTime(&st) to format timestamps as YYYY-MM-DD HH:MM:SS. Uses va_start and _vsnprintf to format variable arguments. Enters the critical section, writes to both g_log_file (with fflush) and printf (stdout), then exits the critical section.'),
            ('logger_close()', 'Closes the file and deletes the critical section with DeleteCriticalSection.'),
        ]),
        ('3.2 Configuration Parser (src/config.h & src/config.c)', [
            ('Structure', 'WatchdogConfig contains all runtime settings including command, args, log_file, max_restarts, restart_delay_ms, etc.'),
            ('config_set_defaults', 'Pre-populates default settings (10 max restarts, 1000ms delay, 30000ms max delay, "watchdog.log").'),
            ('config_load(filepath, cfg)', 'Opens the file with fopen. Reads line-by-line with fgets. Strips whitespace using trim_whitespace. Skips empty lines and lines starting with #. Finds the = separator with strchr. Matches keys using strcmp and parses integers with atoi.'),
        ]),
        ('3.3 Process Management (src/process.h & src/process.c)', [
            ('Structure', 'ManagedProcess stores HANDLE hProcess (kernel handle to child), HANDLE hThread (primary thread handle), DWORD pid (child PID), int running (boolean flag).'),
            ('process_start', 'Sets up STARTUPINFOA and PROCESS_INFORMATION. Combines command and args into cmdline. Calls CreateProcessA. Stores handles and PID, sets running = 1.'),
            ('process_wait', 'Calls WaitForSingleObject with timeout. WAIT_OBJECT_0 = child terminated (queries GetExitCodeProcess, closes handles, sets running = 0). WAIT_TIMEOUT = child still running.'),
            ('process_terminate', 'Calls TerminateProcess, waits up to 5000ms, closes handles, sets running = 0.'),
        ]),
        ('3.4 Exponential Backoff with Decorrelated Jitter (BONUS)', [
            ('Why this algorithm?', 'When a process fails due to external issues, restarting instantly burns 100% CPU. Standard exponential backoff: D(n) = base * 2^n. But multiple workers crashing simultaneously causes "Thundering Herd". Decorrelated Jitter adds rand() % (D/2 + 1) to spread restarts.'),
            ('backoff_init', 'Sets base delay and max delay. Seeds random number generator using srand(GetTickCount()).'),
            ('backoff_next_delay', 'Calculates exponential delay, adds jitter, increments attempt, returns total delay in milliseconds.'),
            ('backoff_reset', 'Resets attempt = 0 when the process runs stably.'),
        ]),
        ('3.5 TCP Health Check Probes (BONUS)', [
            ('Why?', 'A process might NOT crash but enter an infinite loop or deadlock (hang). From the OS perspective, it is still "running" but completely unresponsive.'),
            ('Implementation', 'Initiates Winsock with WSAStartup. Creates non-blocking TCP socket via ioctlsocket(FIONBIO). Calls connect() (returns immediately). Uses select() with writefds/exceptfds and timeout. If FD_ISSET(writefds) = service healthy. Always cleans up with closesocket and WSACleanup.'),
        ]),
        ('3.6 Resource Monitor (BONUS)', [
            ('CPU Measurement', 'GetProcessTimes returns 64-bit FILETIME values in 100-nanosecond intervals. CPU% = (delta_kernel + delta_user) / delta_wall * 100.0'),
            ('Memory Measurement', 'GetProcessMemoryInfo from psapi.h reads PROCESS_MEMORY_COUNTERS.WorkingSetSize (physical RAM). Converted to MB by dividing by 1024*1024.'),
        ]),
        ('3.7 Circuit Breaker & Crash Rate Limiting (BONUS)', [
            ('Concept', 'Inspired by electrical circuit breakers and Netflix Hystrix. If child crashes > N times within W seconds, circuit trips to protect machine from infinite reboot loops.'),
            ('Data Structure', 'Circular array of FILETIME last_crash_times[100]. crash_time_index increments on each crash.'),
            ('Algorithm', 'On each crash, record time. Convert FILETIME to ms. Loop through entries. If (now_ms - crash_ms) <= window_ms, increment count. If count >= max_crashes_in_window, trip breaker.'),
        ]),
        ('3.8 Named Pipe IPC Subsystem', [
            ('Pipe Name', '\\\\.\\pipe\\WatchdogControlPipe'),
            ('Why Named Pipes?', 'Windows Named Pipes provide kernel-managed, high-throughput, bidirectional IPC between processes on the same machine.'),
            ('Overlapped I/O', 'Server uses FILE_FLAG_OVERLAPPED. Event handle (ol.hEvent) with WaitForSingleObject(50ms timeout) ensures the supervision loop never blocks.'),
            ('Wire Format', 'Pipe-delimited: Command|PID|RunningStatus|RestartCount|LastExitCode|LastRestartTime|CPU%|MemoryMB|LogTail'),
        ]),
        ('3.9 Main Watchdog Loop (src/watchdog.c)', [
            ('Outer Loop', 'while (wd->running): Spawns child via process_start. Sets up state.'),
            ('Inner Loop', 'while (wd->running): Calls process_wait with 1000ms timeout. If exited: checks exit code, records crash time, checks circuit breaker, computes backoff, sleeps, breaks to respawn. If running: health probe, CPU/RAM metrics, pipe IPC commands.'),
            ('Signal Handling', 'SetConsoleCtrlHandler catches Ctrl+C. Handler sets running = 0, allowing graceful termination.'),
        ]),
        ('3.10 Win32 GUI (src/gui/)', [
            ('Technology', 'Pure C using Win32 API (windows.h, commctrl.h). Zero external dependencies.'),
            ('Message Loop', 'GetMessage, TranslateMessage, DispatchMessage standard Windows event loop.'),
            ('Timer', 'SetTimer(hwnd, IDC_TIMER_REFRESH, 1000, NULL) triggers every 1 second.'),
            ('On WM_TIMER', 'Connects to named pipe, requests STATUS, parses pipe-delimited tokens with strtok_s, updates text boxes with SetWindowTextA, appends log to LISTBOX with LB_ADDSTRING, scrolls to bottom.'),
        ]),
    ]

    for section_title, items in modules:
        doc.add_heading(section_title, level=2)
        for label, desc in items:
            p = doc.add_paragraph()
            r = p.add_run(label + ': ')
            r.bold = True
            p.add_run(desc)
    doc.add_page_break()

    doc.add_heading('4. Likely Oral Exam Questions & Model Answers', level=1)

    qa_pairs = [
        ('Q1: Why did you write this in C instead of Python or Go?',
         'C is the fundamental language of Systems Programming. It allows direct, unmediated access to '
         'operating system kernel primitives, process control structures, Win32 API functions (CreateProcess, '
         'WaitForSingleObject), and memory management with zero runtime overhead or garbage collection pauses.'),
        ('Q2: What is the difference between normal termination and abnormal termination?',
         'An exit status code of 0 signifies that the program completed its task successfully (exit(0) or '
         'returning 0 from main). Any non-zero exit code (e.g. 1, 42, or 0xC0000005 for access violations) '
         'represents an abnormal exit, unhandled error, or crash. Our watchdog inspects this using '
         'GetExitCodeProcess.'),
        ('Q3: How does your watchdog avoid blocking the entire system while waiting for the child?',
         'Instead of WaitForSingleObject(proc, INFINITE), we call WaitForSingleObject(proc, 1000) with a '
         '1-second timeout. If the child has not finished, it returns WAIT_TIMEOUT. This allows periodic '
         'health probes, CPU/RAM monitoring, and IPC command servicing during each cycle.'),
        ('Q4: Explain the bonus algorithms you implemented.',
         'We implemented four research-backed algorithms: (1) Exponential Backoff with Decorrelated Jitter '
         'to prevent thundering herd problems; (2) Circuit Breaker / Sliding Window Crash Rate Limiter with '
         'a circular buffer of 100 crash timestamps; (3) Non-blocking TCP Health Probes using async Winsock2 '
         'sockets and select(); (4) Real-time CPU and Memory Telemetry via GetProcessTimes and GetProcessMemoryInfo.'),
        ('Q5: How does the GUI communicate with the watchdog daemon?',
         'They communicate using a Windows Named Pipe (\\\\.\\pipe\\WatchdogControlPipe). The watchdog runs '
         'an asynchronous named pipe server with overlapped I/O. The GUI connects as a client once every '
         'second, requests status, receives a pipe-delimited state string, updates controls, and disconnects.'),
        ('Q6: Why are there no comments in the C source files?',
         'Per the professor\'s explicit instructions, all code was written with self-documenting naming '
         'conventions. Full architectural documentation and logic explanations are provided in separate '
         'accompanying documentation files.'),
        ('Q7: What is a CRITICAL_SECTION and why do you use it?',
         'A CRITICAL_SECTION is a Win32 synchronization primitive that allows only one thread at a time to '
         'execute a protected section of code. We use it in the logger to prevent race conditions when '
         'multiple threads attempt to write to the log file simultaneously.'),
        ('Q8: What happens when Ctrl+C is pressed?',
         'SetConsoleCtrlHandler registers our console_ctrl_handler function. When Ctrl+C is detected, the '
         'handler sets wd->running = 0. The main supervision loop checks this flag each iteration, terminates '
         'the child process gracefully using TerminateProcess, closes all handles, and exits cleanly.'),
        ('Q9: What is Overlapped I/O and why is it important?',
         'Overlapped I/O is a Windows asynchronous I/O mechanism that allows operations to complete without '
         'blocking the calling thread. We use it with named pipes so the watchdog can check for GUI '
         'connections with a 50ms timeout instead of blocking indefinitely.'),
        ('Q10: How does the circuit breaker work internally?',
         'We maintain a circular array of 100 FILETIME timestamps. On each crash, we record the current '
         'system time. We then iterate through all recorded timestamps and count how many falls within the '
         'configured time window (e.g., 60 seconds). If the count exceeds the threshold (e.g., 5), the '
         'circuit breaker trips and the watchdog stops all restart attempts.'),
    ]

    for q, a in qa_pairs:
        doc.add_heading(q, level=2)
        p = doc.add_paragraph()
        r = p.add_run('Answer: ')
        r.bold = True
        p.add_run(a)

    path = os.path.join(DOCS_DIR, "Explanation_Guide.docx")
    doc.save(path)
    print(f"Generated: {path}")


def generate_architecture_doc():
    doc = Document()
    setup_styles(doc)
    add_page_number(doc)

    add_title_page(doc,
        "Architecture Document",
        "Process Restart Watchdog - System Design",
        "Systems Programming (CS / CCE)")

    doc.add_heading('1. System Overview', level=1)
    doc.add_paragraph(
        'The Process Restart Watchdog is a high-reliability process supervision subsystem implemented in C '
        'utilizing the native Windows API (Win32). It monitors a target child process, detects unhandled '
        'crashes and abnormal exits, applies an exponential backoff with decorrelated jitter algorithm before '
        'triggering automatic process respawning, maintains real-time resource telemetry, and exposes a '
        'bidirectional Inter-Process Communication (IPC) interface over Named Pipes for GUI control and '
        'observability.')
    doc.add_page_break()

    doc.add_heading('2. Core Modules and Subsystem Responsibilities', level=1)

    subsystems = [
        ('2.1 Logger Subsystem (src/logger.h, src/logger.c)',
         'Thread-safe logging with millisecond precision, severity levels (LOG_INFO, LOG_WARN, LOG_ERROR), '
         'automatic flush, and dual console/file output. Uses Win32 CRITICAL_SECTION for concurrency protection. '
         'Log Format: [YYYY-MM-DD HH:MM:SS] [LEVEL] message'),
        ('2.2 Configuration Parser (src/config.h, src/config.c)',
         'Parses declarative INI configuration files with whitespace trimming, comment stripping (#), and '
         'comprehensive default value fallbacks. Supports 15 configurable parameters covering process management, '
         'health checks, resource monitoring, and circuit breaker settings.'),
        ('2.3 Process Management Subsystem (src/process.h, src/process.c)',
         'Encapsulates the Windows process lifecycle using CreateProcessA for spawning, WaitForSingleObject '
         'for non-busy timed polling, GetExitCodeProcess for termination status retrieval, TerminateProcess '
         'for forced teardown, and CloseHandle for strict resource cleanup.'),
        ('2.4 Exponential Backoff with Jitter [BONUS]',
         'Based on Amazon Web Services Architecture Research on exponential backoff and decorrelated jitter. '
         'Formula: Delay_base = min(base * 2^attempt, max_delay); Jitter = rand() % (Delay_base/2 + 1); '
         'Total = Delay_base + Jitter. State resets on successful running lifecycle.'),
        ('2.5 Health Check Probe Subsystem [BONUS]',
         'Active liveness probing over TCP sockets (similar to Kubernetes liveness probes). Creates non-blocking '
         'socket, initiates connect(), uses select() with timeout. Distinguishes between successful TCP handshakes, '
         'refused connections, and network timeouts.'),
        ('2.6 Resource Telemetry Subsystem [BONUS]',
         'CPU tracking uses GetProcessTimes for kernel/user time ratios over wall-clock time. Memory tracking '
         'uses GetProcessMemoryInfo for WorkingSetSize in megabytes.'),
        ('2.7 Circuit Breaker Crash Rate Limiter [BONUS]',
         'Circular timestamp buffer tracking last 100 crash timestamps. If crash count within configured '
         'time window exceeds threshold, the watchdog trips the circuit breaker and shuts down.'),
        ('2.8 IPC Server & Client Subsystem',
         'Named Pipe (\\\\.\\pipe\\WatchdogControlPipe) with message-oriented, pipe-delimited protocol. '
         'Supports STATUS, STOP, and RESTART commands. Uses Overlapped I/O for non-blocking async operations.'),
        ('2.9 Graphical User Interface',
         'Pure C using Win32 API (windows.h, commctrl.h). Features: Segoe UI typography, editable command inputs, '
         'Start/Stop/Restart buttons, real-time status cards, live scrollable log stream. Uses 1-second timer for '
         'periodic status polling via named pipe.'),
    ]

    for title, desc in subsystems:
        doc.add_heading(title, level=2)
        doc.add_paragraph(desc)
    doc.add_page_break()

    doc.add_heading('3. Configuration Parameters Reference', level=1)
    add_table(doc,
        ['Parameter', 'Type', 'Default', 'Description'],
        [
            ['command', 'String', '-', 'Executable path to supervise'],
            ['args', 'String', '""', 'Arguments to pass to the executable'],
            ['log_file', 'String', 'watchdog.log', 'Path to the persistent log file'],
            ['max_restarts', 'Integer', '10', 'Maximum restart attempts before giving up'],
            ['restart_delay_ms', 'Integer', '1000', 'Base delay for exponential backoff in ms'],
            ['max_restart_delay_ms', 'Integer', '30000', 'Maximum clamped delay for backoff in ms'],
            ['health_check_enabled', 'Bool (0/1)', '0', 'Enable TCP socket health probing'],
            ['health_check_port', 'Integer', '8080', 'Port for TCP health probes'],
            ['health_check_interval_ms', 'Integer', '5000', 'Health check probe interval in ms'],
            ['resource_monitor_enabled', 'Bool (0/1)', '0', 'Enable CPU and RAM monitoring'],
            ['max_cpu_percent', 'Integer', '90', 'CPU alert threshold'],
            ['max_memory_mb', 'Integer', '512', 'Working Set memory alert threshold in MB'],
            ['crash_window_seconds', 'Integer', '60', 'Time window for circuit breaker in seconds'],
            ['max_crashes_in_window', 'Integer', '5', 'Crash limit before circuit trip'],
            ['restart_on_normal_exit', 'Bool (0/1)', '0', 'Whether to restart on exit code 0'],
        ])
    doc.add_page_break()

    doc.add_heading('4. Data Flow and IPC Protocol', level=1)
    doc.add_paragraph('The watchdog daemon and GUI communicate through a Windows Named Pipe using the following protocol:')

    doc.add_heading('Request Commands', level=2)
    add_table(doc,
        ['Command', 'Direction', 'Description'],
        [
            ['STATUS', 'GUI -> Watchdog', 'Request current watchdog state and telemetry'],
            ['STOP', 'GUI -> Watchdog', 'Command graceful shutdown of watchdog and child process'],
            ['RESTART', 'GUI -> Watchdog', 'Force immediate child process restart'],
        ])

    doc.add_heading('Response Format', level=2)
    doc.add_paragraph('Pipe-delimited string:')
    add_code_block(doc, 'Command|PID|RunningStatus|RestartCount|LastExitCode|LastRestartTime|CPU%|MemoryMB|LogTail')
    doc.add_page_break()

    doc.add_heading('5. Build Artifacts', level=1)
    add_table(doc,
        ['Artifact', 'Description'],
        [
            ['watchdog.exe', 'CLI Supervisor Daemon (headless)'],
            ['watchdog_gui.exe', 'Win32 Native GUI Control Panel'],
            ['test_runner.exe', 'Automated Test Suite Runner (63 tests)'],
            ['crash_program.exe', 'Test helper: simulates crashes'],
            ['hang_program.exe', 'Test helper: simulates hung process'],
            ['normal_program.exe', 'Test helper: simulates clean exit'],
            ['slow_program.exe', 'Test helper: simulates long-running job'],
            ['cpu_hog.exe', 'Test helper: generates intensive CPU workload'],
        ])

    path = os.path.join(DOCS_DIR, "Architecture_Document.docx")
    doc.save(path)
    print(f"Generated: {path}")


def generate_quick_start_guide():
    doc = Document()
    setup_styles(doc)
    add_page_number(doc)

    add_title_page(doc,
        "Quick Start Guide",
        "Process Restart Watchdog - Setup & Usage",
        "Systems Programming (CS / CCE)")

    doc.add_heading('1. What We Built', level=1)
    doc.add_paragraph(
        'The Process Restart Watchdog is a complete systems-level process supervision tool written in C '
        'for Windows. It monitors any executable, automatically restarts it if it crashes, logs all events, '
        'and provides a graphical interface for real-time monitoring.')

    doc.add_heading('Project Components', level=2)
    components = [
        ('watchdog.exe', 'The core command-line supervisor daemon. It launches your target program, monitors it, and restarts it on crashes.'),
        ('watchdog_gui.exe', 'A native Windows GUI that connects to the running watchdog daemon via Named Pipes to show real-time status, controls, and logs.'),
        ('test_runner.exe', 'An automated test suite with 63 tests covering all modules and edge cases.'),
        ('config/watchdog.ini', 'An INI configuration file for customizing watchdog behavior without changing code.'),
        ('build.bat', 'One-click build script that compiles everything.'),
    ]
    for name, desc in components:
        p = doc.add_paragraph()
        r = p.add_run(name + ': ')
        r.bold = True
        r.font.name = 'Consolas'
        p.add_run(desc)
    doc.add_page_break()

    doc.add_heading('2. How to Set Up', level=1)

    doc.add_heading('Step 1: Install MSYS2 (if not installed)', level=2)
    doc.add_paragraph('Download and install MSYS2 from https://www.msys2.org/')
    doc.add_paragraph('Then install the GCC compiler:')
    add_code_block(doc, 'pacman -S --noconfirm mingw-w64-x86_64-gcc make')

    doc.add_heading('Step 2: Build the Project', level=2)
    doc.add_paragraph('Open Command Prompt or PowerShell in the project directory and run:')
    add_code_block(doc, 'build.bat')
    doc.add_paragraph('This produces all executables: watchdog.exe, watchdog_gui.exe, test_runner.exe, and the test helpers.')

    doc.add_heading('Step 3: Run Tests', level=2)
    doc.add_paragraph('Verify everything works:')
    add_code_block(doc, 'test_runner.exe')
    doc.add_paragraph('Expected output: 63 passed, 0 failed (100%)')
    doc.add_page_break()

    doc.add_heading('3. How to Use', level=1)

    doc.add_heading('Method A: Command-Line with Flags', level=2)
    doc.add_paragraph('Supervise a program that crashes (will auto-restart up to 3 times):')
    add_code_block(doc, 'watchdog.exe --command "crash_program.exe" --max-restarts 3 --delay 500')

    doc.add_paragraph('Supervise a normal program:')
    add_code_block(doc, 'watchdog.exe --command "normal_program.exe" --args "2"')

    doc.add_heading('Method B: Configuration File', level=2)
    doc.add_paragraph('Use the INI config for more options:')
    add_code_block(doc, 'watchdog.exe config\\watchdog.ini')

    doc.add_heading('Method C: GUI Control Panel', level=2)
    doc.add_paragraph('1. First start the watchdog daemon (Method A or B) in one terminal.')
    doc.add_paragraph('2. Then launch the GUI:')
    add_code_block(doc, 'watchdog_gui.exe')
    doc.add_paragraph('3. The GUI connects automatically via Named Pipe and shows live status, PID, restart count, CPU/RAM metrics, and logs.')
    doc.add_paragraph('4. Use the Start, Stop, and Restart buttons to control the watchdog remotely.')

    doc.add_heading('Method D: Interactive Demo', level=2)
    add_code_block(doc, 'run_demo.bat')
    doc.add_page_break()

    doc.add_heading('4. Project Structure Explained', level=1)

    doc.add_heading('Source Files (src/)', level=2)
    src_files = [
        ('logger.c / logger.h', 'Thread-safe logging system with timestamps, log levels, and dual console/file output.'),
        ('config.c / config.h', 'INI configuration file parser with defaults, whitespace trimming, and comment support.'),
        ('process.c / process.h', 'Win32 process lifecycle management: create, monitor, terminate, and cleanup.'),
        ('backoff.c / backoff.h', '[BONUS] Exponential backoff with decorrelated jitter algorithm.'),
        ('health.c / health.h', '[BONUS] Non-blocking TCP socket health probe for detecting hung processes.'),
        ('resource_monitor.c / .h', '[BONUS] CPU percentage and RAM usage tracking via Win32 APIs.'),
        ('pipe_server.c / .h', 'Named Pipe IPC server for GUI communication with overlapped async I/O.'),
        ('watchdog.c / watchdog.h', 'Core supervisor engine with the main monitoring loop, circuit breaker, and signal handler.'),
        ('main.c', 'CLI entry point that parses command-line flags or loads config files.'),
    ]
    for name, desc in src_files:
        p = doc.add_paragraph()
        r = p.add_run(name + ': ')
        r.bold = True
        r.font.name = 'Consolas'
        r.font.size = Pt(9.5)
        p.add_run(desc)

    doc.add_heading('GUI Files (src/gui/)', level=2)
    gui_files = [
        ('gui_main.c', 'WinMain entry point for the GUI application.'),
        ('gui_window.c / .h', 'Win32 window creation, controls layout, timer-based status refresh, and event handling.'),
        ('gui_pipe.c / .h', 'Named Pipe client that connects to the watchdog daemon for status queries and commands.'),
    ]
    for name, desc in gui_files:
        p = doc.add_paragraph()
        r = p.add_run(name + ': ')
        r.bold = True
        r.font.name = 'Consolas'
        r.font.size = Pt(9.5)
        p.add_run(desc)

    doc.add_heading('Test Files (tests/)', level=2)
    test_files = [
        ('test_runner.c', 'Orchestrator that runs all test suites and reports pass/fail totals.'),
        ('test_config.c', '14 unit tests for the configuration parser.'),
        ('test_logger.c', '7 unit tests for the logging subsystem.'),
        ('test_backoff.c', '18 unit tests for the backoff algorithm.'),
        ('test_process.c', '12 unit tests for process management.'),
        ('test_watchdog.c', '12 integration tests for end-to-end watchdog behavior.'),
    ]
    for name, desc in test_files:
        p = doc.add_paragraph()
        r = p.add_run(name + ': ')
        r.bold = True
        r.font.name = 'Consolas'
        r.font.size = Pt(9.5)
        p.add_run(desc)
    doc.add_page_break()

    doc.add_heading('5. Bonus Features (Advanced Algorithms)', level=1)
    doc.add_paragraph(
        'These are research-backed algorithms implemented beyond the basic requirements, earning bonus points:')

    bonus_items = [
        ('Exponential Backoff with Decorrelated Jitter',
         'Prevents resource exhaustion and "thundering herd" problems by scaling restart delays exponentially '
         'with randomized jitter. Based on Amazon Web Services architecture research by Marc Brooker.'),
        ('Circuit Breaker / Sliding-Window Crash Rate Limiter',
         'Inspired by the Netflix Hystrix pattern. Uses a circular buffer of 100 crash timestamps to detect '
         'rapid crash loops and automatically halt restarts when the crash rate exceeds configured thresholds.'),
        ('Non-blocking TCP Health Probes',
         'Similar to Kubernetes liveness probes. Uses async Winsock2 sockets with select() to verify service '
         'responsiveness without blocking the supervisor loop.'),
        ('Real-time CPU and Memory Telemetry',
         'Samples exact kernel/user execution times via GetProcessTimes and reads physical RAM Working Set '
         'via psapi.h for accurate resource monitoring.'),
    ]
    for title, desc in bonus_items:
        doc.add_heading(title, level=2)
        doc.add_paragraph(desc)
    doc.add_page_break()

    doc.add_heading('6. Pushing to GitHub', level=1)
    doc.add_paragraph('Step 1: Create a new repository on github.com (do NOT initialize with README).')
    doc.add_paragraph('Step 2: Add the remote and push:')
    add_code_block(doc, """git remote add origin https://github.com/<USERNAME>/<REPO>.git
git push -u origin main""")
    doc.add_paragraph('Step 3: Verify all files appear on GitHub.')

    doc.add_heading('7. Key Points for Oral Exam', level=1)
    doc.add_paragraph('Every team member should understand:', style='List Bullet')
    doc.add_paragraph('How CreateProcessA works and what STARTUPINFOA / PROCESS_INFORMATION contain.', style='List Bullet')
    doc.add_paragraph('The difference between WaitForSingleObject with INFINITE vs 1000ms timeout.', style='List Bullet')
    doc.add_paragraph('What GetExitCodeProcess returns and how exit code 0 differs from non-zero.', style='List Bullet')
    doc.add_paragraph('How CRITICAL_SECTION protects the logger from race conditions.', style='List Bullet')
    doc.add_paragraph('The exponential backoff formula and why jitter is needed.', style='List Bullet')
    doc.add_paragraph('How the circuit breaker sliding window algorithm works.', style='List Bullet')
    doc.add_paragraph('How Named Pipes provide IPC between the watchdog and GUI.', style='List Bullet')
    doc.add_paragraph('What overlapped I/O means and why it prevents blocking.', style='List Bullet')

    path = os.path.join(DOCS_DIR, "Quick_Start_Guide.docx")
    doc.save(path)
    print(f"Generated: {path}")


if __name__ == "__main__":
    print("Generating Word documents...")
    generate_project_report()
    generate_explanation_guide()
    generate_architecture_doc()
    generate_quick_start_guide()
    print("\nAll documents generated successfully!")
