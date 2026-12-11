#define _CRT_SECURE_NO_WARNINGS
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <commdlg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "gui_window.h"
#include "gui_pipe.h"
#include "../backoff.h"
#include "../resource_monitor.h"

#define MARGIN 20
#define CONTROL_HEIGHT 28
#define COLOR_BG RGB(17, 24, 39)
#define COLOR_CARD RGB(31, 41, 55)
#define COLOR_INPUT RGB(15, 23, 42)
#define COLOR_TERM RGB(10, 15, 29)
#define COLOR_TEXT RGB(241, 245, 249)
#define COLOR_MUTED RGB(148, 163, 184)
#define COLOR_CYAN RGB(56, 189, 248)
#define COLOR_GREEN RGB(34, 197, 94)
#define COLOR_AMBER RGB(251, 191, 36)
#define COLOR_RED RGB(248, 113, 113)

static HWND g_hMainWnd;
static HINSTANCE g_hInstance;
static HFONT g_hFontTitle, g_hFontBold, g_hFontNormal, g_hFontCode, g_hFontStatus;
static HFONT g_hFontButton;
static HBRUSH g_hBrushBg, g_hBrushCard, g_hBrushInput, g_hBrushTerm;
static HWND g_hEditCmd, g_hEditArgs, g_hEditRestarts, g_hEditDelay, g_hListLog;
static HWND g_hBtnBrowse, g_hBtnStart, g_hBtnStop, g_hBtnRestart;
static HWND g_hBtnDemoCrash, g_hBtnDemoNormal, g_hBtnDemoCircuit, g_hBtnHelp, g_hBtnClear;
static HWND g_hBtnDemoWindow, g_hCheckRestart;
static HANDLE g_hProcessJob;
static WatchdogStatus g_latest_status;
static int g_status_connected, g_supervisor_seen, g_stop_requested;
static int g_live_running;
static unsigned long long g_last_log_sequence, g_fast_poll_until;
static int g_command_x, g_args_x, g_retries_x, g_delay_x, g_input_y;

static void format_anomalies(char *text, size_t capacity, unsigned int flags);

static void set_control_font(HWND control, HFONT font) {
    if (control) SendMessageA(control, WM_SETFONT, (WPARAM)font, TRUE);
}

static void layout_controls(HWND hwnd) {
    RECT client;
    int width, height, input_y = 140, buttons_y = 216;
    int command_x, browse_width = 92, restart_width = 112, delay_width = 112;
    int command_width, args_x, args_width, button_width, gap = 8;
    int i, cards_y = 302, log_y;
    HWND controls[9];
    GetClientRect(hwnd, &client);
    width = client.right;
    height = client.bottom;
    command_x = MARGIN + 12;
    g_input_y = input_y;
    restart_width = width < 1000 ? 98 : 112;
    delay_width = width < 1000 ? 98 : 112;
    command_width = width / 3 - 10;
    if (command_width < 200) command_width = 200;
    if (command_x + command_width + browse_width + gap > width / 2) {
        command_width = width / 2 - command_x - browse_width - gap;
    }
    if (command_width < 120) command_width = 120;
    MoveWindow(g_hEditCmd, command_x, input_y, command_width, CONTROL_HEIGHT, TRUE);
    MoveWindow(g_hBtnBrowse, command_x + command_width + gap, input_y, browse_width, CONTROL_HEIGHT, TRUE);
    args_x = command_x + command_width + browse_width + gap + 18;
    args_width = width - MARGIN - restart_width - delay_width - args_x - 40;
    if (args_width < 100) args_width = 100;
    MoveWindow(g_hEditArgs, args_x, input_y, args_width, CONTROL_HEIGHT, TRUE);
    MoveWindow(g_hEditRestarts, args_x + args_width + 12, input_y, restart_width, CONTROL_HEIGHT, TRUE);
    MoveWindow(g_hEditDelay, args_x + args_width + restart_width + 24, input_y,
               delay_width, CONTROL_HEIGHT, TRUE);
    MoveWindow(g_hCheckRestart, MARGIN + 12, 171, 260, 22, TRUE);
    g_command_x = command_x;
    g_args_x = args_x;
    g_retries_x = args_x + args_width + 12;
    g_delay_x = args_x + args_width + restart_width + 24;
    controls[0] = g_hBtnStart;
    controls[1] = g_hBtnStop;
    controls[2] = g_hBtnRestart;
    controls[3] = g_hBtnDemoCrash;
    controls[4] = g_hBtnDemoNormal;
    controls[5] = g_hBtnDemoCircuit;
    controls[6] = g_hBtnHelp;
    controls[7] = g_hBtnClear;
    controls[8] = g_hBtnDemoWindow;
    button_width = (width - 2 * MARGIN - 4 * gap) / 5;
    for (i = 0; i < 9; i++)
        MoveWindow(controls[i], MARGIN + (i % 5) * (button_width + gap),
                   buttons_y + (i / 5) * 38, button_width, 34, TRUE);
    log_y = cards_y + 184;
    MoveWindow(g_hListLog, MARGIN, log_y, width - 2 * MARGIN,
               height - log_y - MARGIN, TRUE);
}

static void set_input_values(const char *command, const char *args,
                             const char *restarts, const char *delay) {
    SetWindowTextA(g_hEditCmd, command);
    SetWindowTextA(g_hEditArgs, args);
    SetWindowTextA(g_hEditRestarts, restarts);
    SetWindowTextA(g_hEditDelay, delay);
}

static void launch_supervisor(const char *command, const char *args,
                              int max_restarts, int delay_ms) {
    char executable[MAX_PATH], command_line[2048], watchdog_path[MAX_PATH];
    int length;
    STARTUPINFOA startup;
    PROCESS_INFORMATION process;
    if (!g_hProcessJob) {
        MessageBoxA(g_hMainWnd, "The process Job Object is unavailable.",
                    "Launch Error", MB_OK | MB_ICONERROR);
        return;
    }
    if (!gui_pipe_resolve_executable("watchdog.exe", watchdog_path,
                                     sizeof(watchdog_path)) ||
        !gui_pipe_resolve_executable(".", executable, sizeof(executable))) {
        MessageBoxA(g_hMainWnd, "Unable to resolve the GUI executable directory.",
                    "Launch Error", MB_OK | MB_ICONERROR);
        return;
    }
    {
        char *slash = strrchr(executable, '\\');
        if (!slash) {
            MessageBoxA(g_hMainWnd, "Unable to resolve the GUI executable directory.",
                        "Launch Error", MB_OK | MB_ICONERROR);
            return;
        }
        *slash = '\0';
    }
    length = _snprintf(command_line, sizeof(command_line),
                       "\"%s\" --command \"%s\" --args \"%s\" --max-restarts %d --delay %d --resource-monitor%s",
                       watchdog_path, command, args, max_restarts, delay_ms,
                       SendMessageA(g_hCheckRestart, BM_GETCHECK, 0, 0) == BST_CHECKED
                           ? " --restart-on-clean-exit" : "");
    if (length < 0 || (size_t)length >= sizeof(command_line)) {
        MessageBoxA(g_hMainWnd, "The watchdog launch command is too long.",
                    "Launch Error", MB_OK | MB_ICONERROR);
        return;
    }
    memset(&startup, 0, sizeof(startup));
    startup.cb = sizeof(startup);
    memset(&process, 0, sizeof(process));
    if (!CreateProcessA(watchdog_path, command_line, NULL, NULL, FALSE,
                        CREATE_NO_WINDOW | CREATE_SUSPENDED, NULL, executable,
                        &startup, &process)) {
        MessageBoxA(g_hMainWnd, "Failed to launch watchdog.exe.",
                    "Launch Error", MB_OK | MB_ICONERROR);
        return;
    }
    if (!AssignProcessToJobObject(g_hProcessJob, process.hProcess) ||
        ResumeThread(process.hThread) == (DWORD)-1) {
        TerminateProcess(process.hProcess, 1);
        WaitForSingleObject(process.hProcess, 1000);
        CloseHandle(process.hThread);
        CloseHandle(process.hProcess);
        MessageBoxA(g_hMainWnd, "Unable to start the watchdog inside its Job Object.",
                    "Launch Error", MB_OK | MB_ICONERROR);
        return;
    }
    CloseHandle(process.hThread);
    CloseHandle(process.hProcess);
    memset(&g_latest_status, 0, sizeof(g_latest_status));
    g_status_connected = 0;
    g_supervisor_seen = 0;
    g_stop_requested = 0;
    g_live_running = 0;
    g_last_log_sequence = 0;
    SendMessageA(g_hListLog, LB_RESETCONTENT, 0, 0);
    g_fast_poll_until = GetTickCount64() + 5000;
    SetTimer(g_hMainWnd, IDC_TIMER_REFRESH, 50, NULL);
    InvalidateRect(g_hMainWnd, NULL, FALSE);
}

static void trigger_start(void) {
    char command[512], args[512], retries[32], delay_text[32];
    int retry_count, delay_ms;
    GetWindowTextA(g_hEditCmd, command, sizeof(command));
    GetWindowTextA(g_hEditArgs, args, sizeof(args));
    GetWindowTextA(g_hEditRestarts, retries, sizeof(retries));
    GetWindowTextA(g_hEditDelay, delay_text, sizeof(delay_text));
    if (!command[0]) {
        MessageBoxA(g_hMainWnd, "Please enter a target command.", "Input Warning",
                    MB_OK | MB_ICONWARNING);
        return;
    }
    retry_count = atoi(retries);
    delay_ms = atoi(delay_text);
    launch_supervisor(command, args, retry_count > 0 ? retry_count : 5,
                      delay_ms > 0 ? delay_ms : 1000);
}

static void trigger_demo_crash(void) {
    char target[MAX_PATH];
    if (!gui_pipe_resolve_executable("dummy_target.exe", target, sizeof(target))) return;
    set_input_values(target, "--exit-code 1 --sleep 100", "3", "500");
    launch_supervisor(target, "--exit-code 1 --sleep 100", 3, 500);
}

static void trigger_demo_normal(void) {
    char target[MAX_PATH];
    if (!gui_pipe_resolve_executable("dummy_target.exe", target, sizeof(target))) return;
    SendMessageA(g_hCheckRestart, BM_SETCHECK, BST_UNCHECKED, 0);
    set_input_values(target, "--exit-code 0 --sleep 100", "1", "1000");
    launch_supervisor(target, "--exit-code 0 --sleep 100", 1, 1000);
}

static void trigger_demo_circuit(void) {
    char target[MAX_PATH];
    if (!gui_pipe_resolve_executable("dummy_target.exe", target, sizeof(target))) return;
    set_input_values(target, "--exit-code 42 --sleep 100", "10", "200");
    launch_supervisor(target, "--exit-code 42 --sleep 100", 10, 200);
}

static void trigger_demo_window(void) {
    char target[MAX_PATH];
    if (!gui_pipe_resolve_executable("dummy_target.exe", target, sizeof(target))) return;
    SendMessageA(g_hCheckRestart, BM_SETCHECK, BST_CHECKED, 0);
    set_input_values(target, "--gui-window", "100", "1000");
    launch_supervisor(target, "--gui-window", 100, 1000);
}

static int send_pipe_command(const char *command) {
    HANDLE pipe = gui_pipe_connect();
    int result;
    if (pipe == INVALID_HANDLE_VALUE) return 0;
    result = gui_pipe_send_command(pipe, command);
    gui_pipe_disconnect(pipe);
    return result;
}

static void browse_executable(void) {
    OPENFILENAMEA dialog;
    char path[2048] = "";
    memset(&dialog, 0, sizeof(dialog));
    dialog.lStructSize = sizeof(dialog);
    dialog.hwndOwner = g_hMainWnd;
    dialog.lpstrFilter = "Executable files (*.exe)\0*.exe\0All files (*.*)\0*.*\0";
    dialog.lpstrFile = path;
    dialog.nMaxFile = sizeof(path);
    dialog.Flags = OFN_FILEMUSTEXIST | OFN_PATHMUSTEXIST | OFN_NOCHANGEDIR;
    dialog.lpstrDefExt = "exe";
    if (GetOpenFileNameA(&dialog)) SetWindowTextA(g_hEditCmd, path);
}

static void show_help(void) {
    MessageBoxA(g_hMainWnd,
        "INPUTS\n"
        "Command: executable to supervise; Browse selects an .exe.\n"
        "Arguments: arguments passed to the executable.\n"
        "Max Retries: maximum launch/restart attempts.\n"
        "Delay (ms): initial delay before retry; later delays use capped jitter.\n\n"
        "ACTIONS\n"
        "Start Supervisor: launch using the configured inputs.\n"
        "Always Restart: restart even when the child exits with code 0.\n"
        "Stop Supervisor: request graceful shutdown of the active supervisor.\n"
        "Restart Child: stop and restart the supervised child.\n"
        "[!] Crash Demo: repeatedly exit with an error to show retries.\n"
        "[OK] Clean Exit: exit successfully without restart.\n"
        "[CB] Breaker Demo: repeatedly fail to demonstrate circuit state.\n"
        "[APP] Window Demo: close the test window; the supervisor restarts it.\n"
        "[?] Help / Guide: display this guide.\n"
        "[X] Clear Logs: truncate the watchdog log and clear the live view.\n\n"
        "TELEMETRY\n"
        "Breaker states: CLOSED allows attempts; OPEN pauses after repeated failures; "
        "HALF_OPEN permits one probe after cooldown.\n"
        "CPU EWMA smooths recent load; Z > 2.5 indicates a CPU spike. "
        "Anomaly flags identify static CPU/RAM limits, CPU spikes, and sustained RAM growth.",
        "Process Watchdog Guide", MB_OK | MB_ICONINFORMATION);
}

static int status_changed(const WatchdogStatus *status) {
    return memcmp(status, &g_latest_status, sizeof(*status)) != 0;
}

static void append_log_line(const char *line) {
    char copy[PIPE_LOG_LINE_SIZE];
    size_t length = strlen(line);
    int count;
    if (length >= sizeof(copy)) length = sizeof(copy) - 1;
    memcpy(copy, line, length);
    copy[length] = '\0';
    if (*copy) SendMessageA(g_hListLog, LB_ADDSTRING, 0, (LPARAM)copy);
    count = (int)SendMessageA(g_hListLog, LB_GETCOUNT, 0, 0);
    if (count > 0) SendMessageA(g_hListLog, LB_SETTOPINDEX, count - 1, 0);
}

static void sync_log_history(const WatchdogStatus *status) {
    unsigned int i;
    for (i = 0; i < status->log_line_count; i++) {
        unsigned long long sequence = status->log_sequences[i];
        if (sequence > g_last_log_sequence) {
            append_log_line(status->log_lines[i]);
            g_last_log_sequence = sequence;
        }
    }
}

static void read_log_file(void) {
    char path[MAX_PATH], line[8192], matching_line[PIPE_LOG_LINE_SIZE];
    FILE *file;
    char last_line[PIPE_LOG_LINE_SIZE] = "";
    long resume_offset = 0;
    int count, found = 0;
    if (!gui_pipe_resolve_executable("watchdog.log", path, sizeof(path)) ||
        !(file = fopen(path, "rb"))) return;
    count = (int)SendMessageA(g_hListLog, LB_GETCOUNT, 0, 0);
    if (count > 0) {
        SendMessageA(g_hListLog, LB_GETTEXT, count - 1, (LPARAM)last_line);
    } else {
        found = 1;
    }
    while (fgets(line, sizeof(line), file)) {
        size_t length = strlen(line);
        while (length && (line[length - 1] == '\n' || line[length - 1] == '\r'))
            line[--length] = '\0';
        if (count > 0) {
            size_t match_length = length < sizeof(matching_line) - 1
                                ? length : sizeof(matching_line) - 1;
            memcpy(matching_line, line, match_length);
            matching_line[match_length] = '\0';
        }
        if (count > 0 && strcmp(matching_line, last_line) == 0) {
            long offset = ftell(file);
            if (offset >= 0) {
                resume_offset = offset;
                found = 1;
            }
        }
    }
    if (found && fseek(file, resume_offset, SEEK_SET) == 0) {
        while (fgets(line, sizeof(line), file)) {
            size_t length = strlen(line);
            while (length && (line[length - 1] == '\n' || line[length - 1] == '\r'))
                line[--length] = '\0';
            append_log_line(line);
        }
    }
    fclose(file);
}

static int update_telemetry(void) {
    WatchdogStatus status;
    int changed;
    HANDLE pipe = gui_pipe_connect();
    if (pipe == INVALID_HANDLE_VALUE) {
        if (g_status_connected) {
            g_status_connected = 0;
            g_live_running = 0;
            read_log_file();
            return 1;
        }
        return 0;
    }
    if (gui_pipe_request_status(pipe, &status)) {
        changed = !g_status_connected || status_changed(&status);
        sync_log_history(&status);
        g_latest_status = status;
        g_status_connected = 1;
        g_supervisor_seen = 1;
        g_stop_requested = 0;
        g_live_running = status.child_running;
        gui_pipe_disconnect(pipe);
        return changed;
    } else if (g_status_connected) {
        g_status_connected = 0;
        g_live_running = 0;
        read_log_file();
        gui_pipe_disconnect(pipe);
        return 1;
    }
    gui_pipe_disconnect(pipe);
    return 0;
}

static void draw_text(HDC dc, HFONT font, COLORREF color, int x, int y,
                      const char *text) {
    SelectObject(dc, font);
    SetTextColor(dc, color);
    TextOutA(dc, x, y, text, (int)strlen(text));
}

static void draw_badge(HDC dc, int x, int y, const char *text, COLORREF background) {
    RECT rect;
    HBRUSH brush = CreateSolidBrush(background);
    rect.left = x;
    rect.top = y;
    rect.right = x + (int)strlen(text) * 8 + 18;
    rect.bottom = y + 24;
    FillRect(dc, &rect, brush);
    if (brush) DeleteObject(brush);
    draw_text(dc, g_hFontBold, COLOR_BG, x + 8, y + 4, text);
}

static void draw_dashboard(HWND hwnd, HDC dc) {
    RECT client, config, card;
    HPEN pen, old_pen;
    HGDIOBJ old_brush, old_font;
    int width, card_width, card_gap = 12, card_y = 302, i;
    char text[192], anomalies[160];
    GetClientRect(hwnd, &client);
    width = client.right;
    old_font = GetCurrentObject(dc, OBJ_FONT);
    old_brush = GetCurrentObject(dc, OBJ_BRUSH);
    old_pen = GetCurrentObject(dc, OBJ_PEN);
    FillRect(dc, &client, g_hBrushBg);
    SetBkMode(dc, TRANSPARENT);
    draw_text(dc, g_hFontTitle, COLOR_TEXT, MARGIN, 18, "Process Restart Watchdog");
    draw_text(dc, g_hFontNormal, COLOR_MUTED, MARGIN, 48,
              "Win32 process supervision and resilience dashboard");
    config.left = MARGIN; config.top = 78; config.right = width - MARGIN; config.bottom = 202;
    SelectObject(dc, g_hBrushCard);
    pen = CreatePen(PS_SOLID, 1, RGB(51, 65, 85));
    old_pen = SelectObject(dc, pen);
    RoundRect(dc, config.left, config.top, config.right, config.bottom, 12, 12);
    draw_text(dc, g_hFontBold, COLOR_CYAN, MARGIN + 12, 94, "SUPERVISOR CONFIGURATION");
    draw_text(dc, g_hFontNormal, COLOR_MUTED, g_command_x, g_input_y - 24, "Command");
    draw_text(dc, g_hFontNormal, COLOR_MUTED, g_args_x, g_input_y - 24, "Arguments");
    draw_text(dc, g_hFontNormal, COLOR_MUTED, g_retries_x, g_input_y - 24, "Max Retries");
    draw_text(dc, g_hFontNormal, COLOR_MUTED, g_delay_x, g_input_y - 24, "Delay (ms)");
    card_width = (width - 2 * MARGIN - 3 * card_gap) / 4;
    for (i = 0; i < 4; i++) {
        card.left = MARGIN + i * (card_width + card_gap);
        card.top = card_y;
        card.right = card.left + card_width;
        card.bottom = card_y + 112;
        SelectObject(dc, g_hBrushCard);
        RoundRect(dc, card.left, card.top, card.right, card.bottom, 10, 10);
    }
    draw_text(dc, g_hFontBold, COLOR_MUTED, MARGIN + 12, card_y + 12, "SUPERVISOR");
    draw_text(dc, g_hFontBold, COLOR_MUTED, MARGIN + card_width + card_gap + 12,
              card_y + 12, "CHILD PROCESS");
    draw_text(dc, g_hFontBold, COLOR_MUTED, MARGIN + 2 * (card_width + card_gap) + 12,
              card_y + 12, "CPU UTILIZATION");
    draw_text(dc, g_hFontBold, COLOR_MUTED, MARGIN + 3 * (card_width + card_gap) + 12,
              card_y + 12, "WORKING SET RAM");
    if (g_status_connected && g_live_running) {
        draw_badge(dc, MARGIN + 12, card_y + 38, "RUNNING", COLOR_GREEN);
    } else if (g_status_connected) {
        draw_badge(dc, MARGIN + 12, card_y + 38, "RESTARTING", COLOR_AMBER);
    } else if (g_supervisor_seen) {
        draw_badge(dc, MARGIN + 12, card_y + 38,
                   g_stop_requested ? "STOPPED" : "FINISHED",
                   g_stop_requested ? COLOR_MUTED : COLOR_CYAN);
    } else {
        draw_badge(dc, MARGIN + 12, card_y + 38, "STANDBY", COLOR_MUTED);
    }
    {
        COLORREF breaker_color = COLOR_GREEN;
        const char *breaker = "CLOSED";
        if (g_latest_status.breaker_state == CIRCUIT_OPEN) {
            breaker = "OPEN";
            breaker_color = COLOR_RED;
        } else if (g_latest_status.breaker_state == CIRCUIT_HALF_OPEN) {
            breaker = "HALF_OPEN";
            breaker_color = COLOR_AMBER;
        }
        _snprintf(text, sizeof(text), "Breaker: %s", breaker);
        draw_badge(dc, MARGIN + 12, card_y + 75, breaker, breaker_color);
    }
    _snprintf(text, sizeof(text), "PID: %lu", (unsigned long)g_latest_status.child_pid);
    draw_text(dc, g_hFontNormal, COLOR_TEXT, MARGIN + card_width + card_gap + 12, card_y + 42, text);
    _snprintf(text, sizeof(text), "Restarts: %d", g_latest_status.restart_count);
    draw_text(dc, g_hFontNormal, COLOR_MUTED, MARGIN + card_width + card_gap + 12, card_y + 72, text);
    _snprintf(text, sizeof(text), "Last exit: %lu",
              (unsigned long)g_latest_status.last_exit_code);
    draw_text(dc, g_hFontNormal, COLOR_MUTED, MARGIN + card_width + card_gap + 12,
              card_y + 92, text);
    _snprintf(text, sizeof(text), "CPU %.1f%%  EWMA %.1f%%",
              g_latest_status.cpu_percent, g_latest_status.cpu_ewma);
    draw_text(dc, g_hFontNormal, COLOR_CYAN, MARGIN + 2 * (card_width + card_gap) + 12,
              card_y + 42, text);
    _snprintf(text, sizeof(text), "Z-score: %.2f", g_latest_status.cpu_zscore);
    draw_text(dc, g_hFontNormal,
              (g_latest_status.anomaly_flags & RESOURCE_ANOMALY_CPU_ZSCORE) ? COLOR_RED : COLOR_MUTED,
              MARGIN + 2 * (card_width + card_gap) + 12, card_y + 72, text);
    _snprintf(text, sizeof(text), "%.1f MB", g_latest_status.memory_mb);
    draw_text(dc, g_hFontStatus, COLOR_CYAN, MARGIN + 3 * (card_width + card_gap) + 12,
              card_y + 42, text);
    _snprintf(text, sizeof(text), "Growth: %.2f MB/min",
              g_latest_status.memory_growth_mb_per_min);
    draw_text(dc, g_hFontNormal,
              (g_latest_status.anomaly_flags & (RESOURCE_ANOMALY_MEMORY_GROWTH |
               RESOURCE_ANOMALY_MEMORY_THRESHOLD)) ? COLOR_RED : COLOR_MUTED,
              MARGIN + 3 * (card_width + card_gap) + 12, card_y + 72, text);
    format_anomalies(anomalies, sizeof(anomalies), g_latest_status.anomaly_flags);
    draw_text(dc, g_hFontNormal, g_latest_status.anomaly_flags ? COLOR_RED : COLOR_MUTED,
              MARGIN, card_y + 124, anomalies);
    draw_text(dc, g_hFontBold, COLOR_CYAN, MARGIN, card_y + 154,
              "LIVE SUPERVISOR LOG STREAM");
    SelectObject(dc, old_font);
    SelectObject(dc, old_brush);
    SelectObject(dc, old_pen);
    if (pen) DeleteObject(pen);
}

static void format_anomalies(char *text, size_t capacity, unsigned int flags) {
    _snprintf(text, capacity,
              "Anomalies: %s%s%s%s%s",
              flags & RESOURCE_ANOMALY_CPU_THRESHOLD ? "CPU threshold " : "",
              flags & RESOURCE_ANOMALY_MEMORY_THRESHOLD ? "RAM threshold " : "",
              flags & RESOURCE_ANOMALY_CPU_ZSCORE ? "CPU Z-score " : "",
              flags & RESOURCE_ANOMALY_MEMORY_GROWTH ? "RAM growth " : "",
              flags ? "" : "none");
    text[capacity - 1] = '\0';
}

static int create_job(void) {
    JOBOBJECT_EXTENDED_LIMIT_INFORMATION limits;
    g_hProcessJob = CreateJobObjectA(NULL, NULL);
    if (!g_hProcessJob) return 0;
    memset(&limits, 0, sizeof(limits));
    limits.BasicLimitInformation.LimitFlags = JOB_OBJECT_LIMIT_KILL_ON_JOB_CLOSE;
    if (!SetInformationJobObject(g_hProcessJob, JobObjectExtendedLimitInformation,
                                 &limits, sizeof(limits))) {
        CloseHandle(g_hProcessJob);
        g_hProcessJob = NULL;
        return 0;
    }
    return 1;
}

static LRESULT CALLBACK WndProc(HWND hwnd, UINT message, WPARAM wParam, LPARAM lParam) {
    switch (message) {
        case WM_CREATE: {
            g_hFontTitle = CreateFontA(-22, 0, 0, 0, FW_BOLD, FALSE, FALSE, FALSE,
                DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS,
                CLEARTYPE_QUALITY, DEFAULT_PITCH | FF_DONTCARE, "Segoe UI");
            g_hFontBold = CreateFontA(-13, 0, 0, 0, FW_BOLD, FALSE, FALSE, FALSE,
                DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS,
                CLEARTYPE_QUALITY, DEFAULT_PITCH | FF_DONTCARE, "Segoe UI");
            g_hFontNormal = CreateFontA(-13, 0, 0, 0, FW_NORMAL, FALSE, FALSE, FALSE,
                DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS,
                CLEARTYPE_QUALITY, DEFAULT_PITCH | FF_DONTCARE, "Segoe UI");
            g_hFontCode = CreateFontA(-12, 0, 0, 0, FW_NORMAL, FALSE, FALSE, FALSE,
                DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS,
                CLEARTYPE_QUALITY, FIXED_PITCH | FF_MODERN, "Consolas");
            g_hFontStatus = CreateFontA(-18, 0, 0, 0, FW_BOLD, FALSE, FALSE, FALSE,
                DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS,
                CLEARTYPE_QUALITY, DEFAULT_PITCH | FF_DONTCARE, "Segoe UI");
            g_hFontButton = CreateFontA(-11, 0, 0, 0, FW_NORMAL, FALSE, FALSE, FALSE,
                DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS,
                CLEARTYPE_QUALITY, DEFAULT_PITCH | FF_DONTCARE, "Segoe UI");
            g_hBrushBg = CreateSolidBrush(COLOR_BG);
            g_hBrushCard = CreateSolidBrush(COLOR_CARD);
            g_hBrushInput = CreateSolidBrush(COLOR_INPUT);
            g_hBrushTerm = CreateSolidBrush(COLOR_TERM);
            g_hEditCmd = CreateWindowExA(WS_EX_CLIENTEDGE, "EDIT", "cmd.exe",
                WS_CHILD | WS_VISIBLE | ES_AUTOHSCROLL, 0, 0, 1, 1,
                hwnd, (HMENU)IDC_EDIT_CMD, g_hInstance, NULL);
            g_hBtnBrowse = CreateWindowA("BUTTON", "Browse...",
                WS_CHILD | WS_VISIBLE | BS_PUSHBUTTON, 0, 0, 1, 1,
                hwnd, (HMENU)IDC_BTN_BROWSE, g_hInstance, NULL);
            g_hEditArgs = CreateWindowExA(WS_EX_CLIENTEDGE, "EDIT", "/c exit 1",
                WS_CHILD | WS_VISIBLE | ES_AUTOHSCROLL, 0, 0, 1, 1,
                hwnd, (HMENU)IDC_EDIT_ARGS, g_hInstance, NULL);
            g_hEditRestarts = CreateWindowExA(WS_EX_CLIENTEDGE, "EDIT", "3",
                WS_CHILD | WS_VISIBLE | ES_AUTOHSCROLL, 0, 0, 1, 1,
                hwnd, (HMENU)IDC_EDIT_RESTARTS, g_hInstance, NULL);
            g_hEditDelay = CreateWindowExA(WS_EX_CLIENTEDGE, "EDIT", "500",
                WS_CHILD | WS_VISIBLE | ES_AUTOHSCROLL, 0, 0, 1, 1,
                hwnd, (HMENU)IDC_EDIT_DELAY, g_hInstance, NULL);
            g_hCheckRestart = CreateWindowA("BUTTON", "Always Restart (even Exit 0)",
                WS_CHILD | WS_VISIBLE | BS_AUTOCHECKBOX, 0, 0, 1, 1,
                hwnd, (HMENU)IDC_CHECK_RESTART, g_hInstance, NULL);
            g_hBtnStart = CreateWindowA("BUTTON", "Start Supervisor",
                WS_CHILD | WS_VISIBLE | BS_PUSHBUTTON, 0, 0, 1, 1,
                hwnd, (HMENU)IDC_BTN_START, g_hInstance, NULL);
            g_hBtnStop = CreateWindowA("BUTTON", "Stop Supervisor",
                WS_CHILD | WS_VISIBLE | BS_PUSHBUTTON, 0, 0, 1, 1,
                hwnd, (HMENU)IDC_BTN_STOP, g_hInstance, NULL);
            g_hBtnRestart = CreateWindowA("BUTTON", "Restart Child",
                WS_CHILD | WS_VISIBLE | BS_PUSHBUTTON, 0, 0, 1, 1,
                hwnd, (HMENU)IDC_BTN_RESTART, g_hInstance, NULL);
            g_hBtnDemoCrash = CreateWindowA("BUTTON", "[!] Crash Demo",
                WS_CHILD | WS_VISIBLE | BS_PUSHBUTTON, 0, 0, 1, 1,
                hwnd, (HMENU)IDC_BTN_DEMO_CRASH, g_hInstance, NULL);
            g_hBtnDemoNormal = CreateWindowA("BUTTON", "[OK] Clean Exit",
                WS_CHILD | WS_VISIBLE | BS_PUSHBUTTON, 0, 0, 1, 1,
                hwnd, (HMENU)IDC_BTN_DEMO_NORMAL, g_hInstance, NULL);
            g_hBtnDemoCircuit = CreateWindowA("BUTTON", "[CB] Breaker Demo",
                WS_CHILD | WS_VISIBLE | BS_PUSHBUTTON, 0, 0, 1, 1,
                hwnd, (HMENU)IDC_BTN_DEMO_CIRCUIT, g_hInstance, NULL);
            g_hBtnHelp = CreateWindowA("BUTTON", "[?] Help / Guide",
                WS_CHILD | WS_VISIBLE | BS_PUSHBUTTON, 0, 0, 1, 1,
                hwnd, (HMENU)IDC_BTN_HELP, g_hInstance, NULL);
            g_hBtnClear = CreateWindowA("BUTTON", "[X] Clear Logs",
                WS_CHILD | WS_VISIBLE | BS_PUSHBUTTON, 0, 0, 1, 1,
                hwnd, (HMENU)IDC_BTN_CLEAR_LOGS, g_hInstance, NULL);
            g_hBtnDemoWindow = CreateWindowA("BUTTON", "[APP] Window Demo",
                WS_CHILD | WS_VISIBLE | BS_PUSHBUTTON, 0, 0, 1, 1,
                hwnd, (HMENU)IDC_BTN_DEMO_WINDOW, g_hInstance, NULL);
            g_hListLog = CreateWindowExA(WS_EX_CLIENTEDGE, "LISTBOX", "",
                WS_CHILD | WS_VISIBLE | WS_VSCROLL | LBS_NOTIFY |
                LBS_OWNERDRAWFIXED | LBS_HASSTRINGS, 0, 0, 1, 1,
                hwnd, (HMENU)IDC_LIST_LOG, g_hInstance, NULL);
            if (!g_hFontTitle || !g_hFontBold || !g_hFontNormal || !g_hFontCode ||
                !g_hFontStatus || !g_hFontButton || !g_hBrushBg || !g_hBrushCard || !g_hBrushInput ||
                !g_hBrushTerm || !g_hEditCmd || !g_hBtnBrowse || !g_hEditArgs ||
                !g_hEditRestarts || !g_hEditDelay || !g_hBtnStart || !g_hBtnStop ||
                !g_hBtnRestart || !g_hBtnDemoCrash || !g_hBtnDemoNormal ||
                !g_hBtnDemoCircuit || !g_hBtnHelp || !g_hBtnClear ||
                !g_hBtnDemoWindow || !g_hCheckRestart || !g_hListLog ||
                !create_job()) return -1;
            set_control_font(g_hEditCmd, g_hFontNormal);
            set_control_font(g_hEditArgs, g_hFontNormal);
            set_control_font(g_hEditRestarts, g_hFontNormal);
            set_control_font(g_hEditDelay, g_hFontNormal);
            set_control_font(g_hCheckRestart, g_hFontNormal);
            set_control_font(g_hListLog, g_hFontCode);
            set_control_font(g_hBtnBrowse, g_hFontButton);
            set_control_font(g_hBtnStart, g_hFontButton);
            set_control_font(g_hBtnStop, g_hFontButton);
            set_control_font(g_hBtnRestart, g_hFontButton);
            set_control_font(g_hBtnDemoCrash, g_hFontButton);
            set_control_font(g_hBtnDemoNormal, g_hFontButton);
            set_control_font(g_hBtnDemoCircuit, g_hFontButton);
            set_control_font(g_hBtnHelp, g_hFontButton);
            set_control_font(g_hBtnClear, g_hFontButton);
            set_control_font(g_hBtnDemoWindow, g_hFontButton);
            layout_controls(hwnd);
            if (!SetTimer(hwnd, IDC_TIMER_REFRESH, 500, NULL)) return -1;
            return 0;
        }
        case WM_ERASEBKGND:
            return 1;
        case WM_GETMINMAXINFO: {
            MINMAXINFO *limits = (MINMAXINFO *)lParam;
            limits->ptMinTrackSize.x = IDC_MIN_WIDTH;
            limits->ptMinTrackSize.y = IDC_MIN_HEIGHT;
            return 0;
        }
        case WM_SIZE:
            layout_controls(hwnd);
            InvalidateRect(hwnd, NULL, FALSE);
            return 0;
        case WM_MEASUREITEM: {
            LPMEASUREITEMSTRUCT measure = (LPMEASUREITEMSTRUCT)lParam;
            if (measure->CtlID == IDC_LIST_LOG) {
                measure->itemHeight = 20;
                return TRUE;
            }
            break;
        }
        case WM_DRAWITEM: {
            LPDRAWITEMSTRUCT item = (LPDRAWITEMSTRUCT)lParam;
            if (item->CtlID == IDC_LIST_LOG && item->itemID != (UINT)-1) {
                char text[512];
                HBRUSH brush;
                HGDIOBJ old_font;
                COLORREF color = RGB(226, 232, 240);
                SendMessageA(item->hwndItem, LB_GETTEXT, item->itemID, (LPARAM)text);
                brush = CreateSolidBrush((item->itemState & ODS_SELECTED) ?
                                         RGB(30, 41, 59) : COLOR_TERM);
                FillRect(item->hDC, &item->rcItem, brush);
                if (brush) DeleteObject(brush);
                if (strstr(text, "[ERROR]")) color = COLOR_RED;
                else if (strstr(text, "[WARN]")) color = COLOR_AMBER;
                else if (strstr(text, "[INFO]")) color = COLOR_CYAN;
                old_font = SelectObject(item->hDC, g_hFontCode);
                SetTextColor(item->hDC, color);
                SetBkMode(item->hDC, TRANSPARENT);
                item->rcItem.left += 8;
                DrawTextA(item->hDC, text, -1, &item->rcItem, DT_SINGLELINE | DT_VCENTER);
                SelectObject(item->hDC, old_font);
                return TRUE;
            }
            break;
        }
        case WM_TIMER:
            if (wParam == IDC_TIMER_REFRESH) {
                if (update_telemetry()) InvalidateRect(hwnd, NULL, FALSE);
                if (g_fast_poll_until && GetTickCount64() >= g_fast_poll_until) {
                    g_fast_poll_until = 0;
                    SetTimer(hwnd, IDC_TIMER_REFRESH, 500, NULL);
                }
            }
            return 0;
        case WM_COMMAND:
            switch (LOWORD(wParam)) {
                case IDC_BTN_START: trigger_start(); break;
                case IDC_BTN_STOP:
                    if (send_pipe_command("STOP")) {
                        g_stop_requested = 1;
                        g_live_running = 0;
                        g_latest_status.child_running = 0;
                        InvalidateRect(hwnd, NULL, FALSE);
                    }
                    break;
                case IDC_BTN_RESTART: send_pipe_command("RESTART"); break;
                case IDC_BTN_DEMO_CRASH: trigger_demo_crash(); break;
                case IDC_BTN_DEMO_NORMAL: trigger_demo_normal(); break;
                case IDC_BTN_DEMO_CIRCUIT: trigger_demo_circuit(); break;
                case IDC_BTN_DEMO_WINDOW: trigger_demo_window(); break;
                case IDC_BTN_BROWSE: browse_executable(); break;
                case IDC_BTN_HELP: show_help(); break;
                case IDC_BTN_CLEAR_LOGS:
                    if (send_pipe_command("CLEAR_LOGS")) {
                        g_last_log_sequence = 0;
                        SendMessageA(g_hListLog, LB_RESETCONTENT, 0, 0);
                    }
                    else MessageBoxA(hwnd, "Unable to contact the watchdog pipe.",
                                     "Clear Logs", MB_OK | MB_ICONWARNING);
                    break;
            }
            return 0;
        case WM_CTLCOLOREDIT: {
            HDC dc = (HDC)wParam;
            SetTextColor(dc, COLOR_TEXT);
            SetBkColor(dc, COLOR_INPUT);
            return (LRESULT)g_hBrushInput;
        }
        case WM_CTLCOLORLISTBOX: {
            HDC dc = (HDC)wParam;
            SetTextColor(dc, RGB(226, 232, 240));
            SetBkColor(dc, COLOR_TERM);
            return (LRESULT)g_hBrushTerm;
        }
        case WM_CTLCOLORBTN: {
            HDC dc = (HDC)wParam;
            SetTextColor(dc, COLOR_TEXT);
            SetBkColor(dc, COLOR_CARD);
            return (LRESULT)g_hBrushCard;
        }
        case WM_PAINT: {
            PAINTSTRUCT paint;
            HDC window_dc = BeginPaint(hwnd, &paint);
            RECT client;
            HDC memory_dc;
            HBITMAP bitmap, old_bitmap;
            GetClientRect(hwnd, &client);
            memory_dc = CreateCompatibleDC(window_dc);
            bitmap = memory_dc ? CreateCompatibleBitmap(window_dc, client.right, client.bottom) : NULL;
            if (!memory_dc || !bitmap) {
                if (bitmap) DeleteObject(bitmap);
                if (memory_dc) DeleteDC(memory_dc);
                draw_dashboard(hwnd, window_dc);
            } else {
                old_bitmap = SelectObject(memory_dc, bitmap);
                draw_dashboard(hwnd, memory_dc);
                BitBlt(window_dc, 0, 0, client.right, client.bottom,
                       memory_dc, 0, 0, SRCCOPY);
                SelectObject(memory_dc, old_bitmap);
                DeleteObject(bitmap);
                DeleteDC(memory_dc);
            }
            EndPaint(hwnd, &paint);
            return 0;
        }
        case WM_DESTROY: {
            HWND child;
            HFONT stock_font = (HFONT)GetStockObject(DEFAULT_GUI_FONT);
            KillTimer(hwnd, IDC_TIMER_REFRESH);
            for (child = GetWindow(hwnd, GW_CHILD); child;
                 child = GetWindow(child, GW_HWNDNEXT))
                SendMessageA(child, WM_SETFONT, (WPARAM)stock_font, FALSE);
            if (g_hProcessJob) {
                CloseHandle(g_hProcessJob);
                g_hProcessJob = NULL;
            }
            if (g_hFontTitle) DeleteObject(g_hFontTitle);
            if (g_hFontBold) DeleteObject(g_hFontBold);
            if (g_hFontNormal) DeleteObject(g_hFontNormal);
            if (g_hFontCode) DeleteObject(g_hFontCode);
            if (g_hFontStatus) DeleteObject(g_hFontStatus);
            if (g_hFontButton) DeleteObject(g_hFontButton);
            if (g_hBrushBg) DeleteObject(g_hBrushBg);
            if (g_hBrushCard) DeleteObject(g_hBrushCard);
            if (g_hBrushInput) DeleteObject(g_hBrushInput);
            if (g_hBrushTerm) DeleteObject(g_hBrushTerm);
            PostQuitMessage(0);
            return 0;
        }
    }
    return DefWindowProcA(hwnd, message, wParam, lParam);
}

int gui_create_window(HINSTANCE hInstance) {
    WNDCLASSEXA window_class;
    g_hInstance = hInstance;
    memset(&window_class, 0, sizeof(window_class));
    window_class.cbSize = sizeof(window_class);
    window_class.lpfnWndProc = WndProc;
    window_class.hInstance = hInstance;
    window_class.hCursor = LoadCursor(NULL, IDC_ARROW);
    window_class.hbrBackground = NULL;
    window_class.lpszClassName = "WatchdogModernGUI";
    window_class.hIcon = LoadIcon(NULL, IDI_APPLICATION);
    window_class.hIconSm = LoadIcon(NULL, IDI_APPLICATION);
    if (!RegisterClassExA(&window_class)) return 0;
    g_hMainWnd = CreateWindowExA(0, window_class.lpszClassName,
        "Process Restart Watchdog - Resilience Dashboard",
        WS_OVERLAPPEDWINDOW, CW_USEDEFAULT, CW_USEDEFAULT, 1020, 700,
        NULL, NULL, hInstance, NULL);
    if (!g_hMainWnd) return 0;
    ShowWindow(g_hMainWnd, SW_SHOW);
    UpdateWindow(g_hMainWnd);
    return 1;
}

int gui_run_message_loop(void) {
    MSG message;
    int result;
    while ((result = (int)GetMessageA(&message, NULL, 0, 0)) > 0) {
        TranslateMessage(&message);
        DispatchMessageA(&message);
    }
    return result < 0 ? 1 : (int)message.wParam;
}
