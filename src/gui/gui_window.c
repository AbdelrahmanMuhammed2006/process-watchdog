#define _CRT_SECURE_NO_WARNINGS
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "gui_window.h"
#include "gui_pipe.h"
#include "../backoff.h"
#include "../resource_monitor.h"

static HWND g_hMainWnd = NULL;
static HINSTANCE g_hInstance = NULL;

static HFONT g_hFontTitle = NULL;
static HFONT g_hFontBold = NULL;
static HFONT g_hFontNormal = NULL;
static HFONT g_hFontCode = NULL;
static HFONT g_hFontStatus = NULL;

static HBRUSH g_hBrushBg = NULL;
static HBRUSH g_hBrushCard = NULL;
static HBRUSH g_hBrushInput = NULL;
static HBRUSH g_hBrushTerm = NULL;

static HWND g_hEditCmd = NULL;
static HWND g_hEditArgs = NULL;
static HWND g_hEditRestarts = NULL;
static HWND g_hEditDelay = NULL;

static HWND g_hBtnStart = NULL;
static HWND g_hBtnStop = NULL;
static HWND g_hBtnRestart = NULL;

static HWND g_hBtnDemoCrash = NULL;
static HWND g_hBtnDemoNormal = NULL;
static HWND g_hBtnDemoCircuit = NULL;

static HWND g_hListLog = NULL;

static WatchdogStatus g_latest_status;
static int g_status_connected = 0;
static double g_live_cpu = 0.0;
static double g_live_mem = 0.0;
static int g_live_restarts = 0;
static DWORD g_live_pid = 0;
static DWORD g_live_exit_code = 0;
static int g_live_running = 0;

static void append_anomaly(char *text, size_t capacity, const char *name, int *first) {
    size_t length = strlen(text);
    if (length >= capacity) return;
    _snprintf(text + length, capacity - length, "%s%s", *first ? "" : ", ", name);
    text[capacity - 1] = '\0';
    *first = 0;
}

static void format_anomalies(char *text, size_t capacity, unsigned int flags) {
    int first = 1;
    _snprintf(text, capacity, "Anomalies: ");
    text[capacity - 1] = '\0';
    if (flags & RESOURCE_ANOMALY_CPU_THRESHOLD)
        append_anomaly(text, capacity, "CPU threshold", &first);
    if (flags & RESOURCE_ANOMALY_MEMORY_THRESHOLD)
        append_anomaly(text, capacity, "RAM threshold", &first);
    if (flags & RESOURCE_ANOMALY_CPU_ZSCORE)
        append_anomaly(text, capacity, "CPU Z-score", &first);
    if (flags & RESOURCE_ANOMALY_MEMORY_GROWTH)
        append_anomaly(text, capacity, "RAM growth", &first);
    if (first) append_anomaly(text, capacity, "none", &first);
}

static void start_watchdog_process(const char *cmd, const char *args, int max_restarts, int delay_ms) {
    char exe_dir[MAX_PATH];
    DWORD path_length = GetModuleFileNameA(NULL, exe_dir, sizeof(exe_dir));
    int command_length;
    if (!path_length || path_length >= sizeof(exe_dir)) {
        MessageBoxA(g_hMainWnd, "Unable to locate the GUI executable directory.",
                    "Process Error", MB_OK | MB_ICONERROR);
        return;
    }
    exe_dir[path_length] = '\0';
    char *last_slash = strrchr(exe_dir, '\\');
    if (!last_slash) {
        MessageBoxA(g_hMainWnd, "Unable to resolve the watchdog executable path.",
                    "Process Error", MB_OK | MB_ICONERROR);
        return;
    }
    *last_slash = '\0';

    char cmdline[2048];
    command_length = _snprintf(cmdline, sizeof(cmdline),
                               "\"%s\\watchdog.exe\" --command \"%s\" --args \"%s\" --max-restarts %d --delay %d",
                               exe_dir, cmd, args, max_restarts, delay_ms);
    if (command_length < 0 || (size_t)command_length >= sizeof(cmdline)) {
        MessageBoxA(g_hMainWnd, "The watchdog launch command is too long.",
                    "Process Error", MB_OK | MB_ICONERROR);
        return;
    }

    STARTUPINFOA si;
    PROCESS_INFORMATION pi;
    memset(&si, 0, sizeof(si));
    si.cb = sizeof(si);
    memset(&pi, 0, sizeof(pi));

    if (CreateProcessA(NULL, cmdline, NULL, NULL, FALSE, CREATE_NO_WINDOW, NULL, exe_dir, &si, &pi)) {
        CloseHandle(pi.hThread);
        CloseHandle(pi.hProcess);
    } else {
        MessageBoxA(g_hMainWnd,
                    "Failed to launch watchdog.exe. Ensure watchdog.exe is compiled in the same folder.",
                    "Process Error", MB_OK | MB_ICONERROR);
    }
}

static void trigger_start(void) {
    char cmd[256];
    char args[512];
    char restarts_str[32];
    char delay_str[32];

    GetWindowTextA(g_hEditCmd, cmd, sizeof(cmd));
    GetWindowTextA(g_hEditArgs, args, sizeof(args));
    GetWindowTextA(g_hEditRestarts, restarts_str, sizeof(restarts_str));
    GetWindowTextA(g_hEditDelay, delay_str, sizeof(delay_str));

    if (strlen(cmd) == 0) {
        MessageBoxA(g_hMainWnd, "Please enter a target command.", "Input Warning", MB_OK | MB_ICONWARNING);
        return;
    }

    int restarts = atoi(restarts_str);
    if (restarts <= 0) {
        restarts = 5;
    }

    int delay = atoi(delay_str);
    if (delay <= 0) {
        delay = 1000;
    }

    start_watchdog_process(cmd, args, restarts, delay);
}

static void trigger_demo_crash(void) {
    SetWindowTextA(g_hEditCmd, "cmd.exe");
    SetWindowTextA(g_hEditArgs, "/c exit 1");
    SetWindowTextA(g_hEditRestarts, "3");
    SetWindowTextA(g_hEditDelay, "500");
    start_watchdog_process("cmd.exe", "/c exit 1", 3, 500);
}

static void trigger_demo_normal(void) {
    SetWindowTextA(g_hEditCmd, "cmd.exe");
    SetWindowTextA(g_hEditArgs, "/c exit 0");
    SetWindowTextA(g_hEditRestarts, "1");
    SetWindowTextA(g_hEditDelay, "1000");
    start_watchdog_process("cmd.exe", "/c exit 0", 1, 1000);
}

static void trigger_demo_circuit(void) {
    SetWindowTextA(g_hEditCmd, "cmd.exe");
    SetWindowTextA(g_hEditArgs, "/c ping 127.0.0.1 -n 2 >nul && exit 42");
    SetWindowTextA(g_hEditRestarts, "5");
    SetWindowTextA(g_hEditDelay, "200");
    start_watchdog_process("cmd.exe", "/c ping 127.0.0.1 -n 2 >nul && exit 42", 5, 200);
}

static void trigger_stop(void) {
    HANDLE hPipe = gui_pipe_connect();
    if (hPipe != INVALID_HANDLE_VALUE) {
        gui_pipe_send_command(hPipe, "STOP");
        gui_pipe_disconnect(hPipe);
    }
}

static void trigger_restart(void) {
    HANDLE hPipe = gui_pipe_connect();
    if (hPipe != INVALID_HANDLE_VALUE) {
        gui_pipe_send_command(hPipe, "RESTART");
        gui_pipe_disconnect(hPipe);
    }
}

static void update_telemetry(void) {
    HANDLE hPipe = gui_pipe_connect();
    if (hPipe == INVALID_HANDLE_VALUE) {
        g_status_connected = 0;
        InvalidateRect(g_hMainWnd, NULL, FALSE);
        return;
    }

    if (gui_pipe_request_status(hPipe, &g_latest_status)) {
        g_status_connected = 1;
        g_live_running = g_latest_status.child_running;
        g_live_pid = g_latest_status.child_pid;
        g_live_restarts = g_latest_status.restart_count;
        g_live_exit_code = g_latest_status.last_exit_code;
        g_live_cpu = g_latest_status.cpu_percent;
        g_live_mem = g_latest_status.memory_mb;

        SendMessageA(g_hListLog, LB_RESETCONTENT, 0, 0);
        if (strlen(g_latest_status.log_tail) > 0) {
            char log_copy[2048];
            char *line;
            char *ctx;

            strncpy(log_copy, g_latest_status.log_tail, sizeof(log_copy) - 1);
            log_copy[sizeof(log_copy) - 1] = '\0';

            line = strtok_s(log_copy, "\n", &ctx);
            while (line != NULL) {
                if (strlen(line) > 0) {
                    SendMessageA(g_hListLog, LB_ADDSTRING, 0, (LPARAM)line);
                }
                line = strtok_s(NULL, "\n", &ctx);
            }

            int count = (int)SendMessageA(g_hListLog, LB_GETCOUNT, 0, 0);
            if (count > 0) {
                SendMessageA(g_hListLog, LB_SETTOPINDEX, count - 1, 0);
            }
        }
    } else {
        g_status_connected = 0;
    }

    gui_pipe_disconnect(hPipe);
    InvalidateRect(g_hMainWnd, NULL, FALSE);
}

static void paint_custom_ui(HWND hwnd, HDC hdc) {
    RECT rcClient;
    HGDIOBJ old_font = GetCurrentObject(hdc, OBJ_FONT);
    HGDIOBJ old_brush = GetCurrentObject(hdc, OBJ_BRUSH);
    HGDIOBJ old_pen = GetCurrentObject(hdc, OBJ_PEN);
    GetClientRect(hwnd, &rcClient);

    FillRect(hdc, &rcClient, g_hBrushBg);

    SetBkMode(hdc, TRANSPARENT);

    SelectObject(hdc, g_hFontTitle);
    SetTextColor(hdc, RGB(248, 250, 252));
    TextOutA(hdc, 24, 18, "Process Restart Watchdog", 24);

    SelectObject(hdc, g_hFontNormal);
    SetTextColor(hdc, RGB(148, 163, 184));
    TextOutA(hdc, 24, 46, "Win32 Systems Programming Project 74 • Real-Time Resilience Dashboard", 71);

    HPEN hPenBorder = CreatePen(PS_SOLID, 1, RGB(51, 65, 85));
    SelectObject(hdc, hPenBorder);

    RECT rcConfig = { 20, 76, 764, 190 };
    SelectObject(hdc, g_hBrushCard);
    RoundRect(hdc, rcConfig.left, rcConfig.top, rcConfig.right, rcConfig.bottom, 12, 12);

    SelectObject(hdc, g_hFontBold);
    SetTextColor(hdc, RGB(56, 189, 248));
    TextOutA(hdc, 34, 88, "SUPERVISOR CONFIGURATION & QUICK PRESETS", 40);

    SelectObject(hdc, g_hFontNormal);
    SetTextColor(hdc, RGB(203, 213, 225));
    TextOutA(hdc, 34, 122, "Command:", 8);
    TextOutA(hdc, 220, 122, "Arguments:", 10);
    TextOutA(hdc, 550, 122, "Max Retries:", 12);
    TextOutA(hdc, 660, 122, "Delay (ms):", 11);

    int card_y = 246;
    int card_w = 174;
    int card_h = 92;
    int card_gap = 16;
    int start_x = 20;

    for (int i = 0; i < 4; i++) {
        RECT rc = { start_x + i * (card_w + card_gap), card_y,
                    start_x + i * (card_w + card_gap) + card_w, card_y + card_h };
        SelectObject(hdc, g_hBrushCard);
        RoundRect(hdc, rc.left, rc.top, rc.right, rc.bottom, 10, 10);
    }

    SelectObject(hdc, g_hFontBold);
    SetTextColor(hdc, RGB(148, 163, 184));

    TextOutA(hdc, start_x + 12, card_y + 10, "SUPERVISOR STATE", 16);
    TextOutA(hdc, start_x + (card_w + card_gap) + 12, card_y + 10, "CHILD PROCESS", 13);
    TextOutA(hdc, start_x + 2 * (card_w + card_gap) + 12, card_y + 10, "CPU UTILIZATION", 15);
    TextOutA(hdc, start_x + 3 * (card_w + card_gap) + 12, card_y + 10, "WORKING SET RAM", 15);

    SelectObject(hdc, g_hFontStatus);
    if (!g_status_connected) {
        SetTextColor(hdc, RGB(148, 163, 184));
        TextOutA(hdc, start_x + 12, card_y + 36, "STANDBY", 7);
    } else if (g_live_running) {
        SetTextColor(hdc, RGB(34, 197, 94));
        TextOutA(hdc, start_x + 12, card_y + 36, "RUNNING", 7);
    } else if (g_live_exit_code != 0) {
        SetTextColor(hdc, RGB(239, 68, 68));
        TextOutA(hdc, start_x + 12, card_y + 36, "CRASHED", 7);
    } else {
        SetTextColor(hdc, RGB(56, 189, 248));
        TextOutA(hdc, start_x + 12, card_y + 36, "STOPPED", 7);
    }

    {
        const char *breaker = "CLOSED";
        char breaker_text[48];
        if (g_status_connected && g_latest_status.breaker_state == CIRCUIT_OPEN)
            breaker = "OPEN";
        else if (g_status_connected && g_latest_status.breaker_state == CIRCUIT_HALF_OPEN)
            breaker = "HALF-OPEN";
        _snprintf(breaker_text, sizeof(breaker_text), "Breaker: %s", breaker);
        SetTextColor(hdc, RGB(203, 213, 225));
        SelectObject(hdc, g_hFontNormal);
        TextOutA(hdc, start_x + 12, card_y + 64, breaker_text, (int)strlen(breaker_text));
    }

    SelectObject(hdc, g_hFontNormal);
    char buf[128];
    if (g_status_connected && g_live_running) {
        _snprintf(buf, sizeof(buf), "PID: %lu  | Exit: %lu", g_live_pid, g_live_exit_code);
    } else {
        _snprintf(buf, sizeof(buf), "Last Exit: %lu", g_live_exit_code);
    }
    SetTextColor(hdc, RGB(241, 245, 249));
    TextOutA(hdc, start_x + (card_w + card_gap) + 12, card_y + 38, buf, (int)strlen(buf));

    _snprintf(buf, sizeof(buf), "Restarts: %d attempts", g_live_restarts);
    SetTextColor(hdc, RGB(148, 163, 184));
    TextOutA(hdc, start_x + (card_w + card_gap) + 12, card_y + 60, buf, (int)strlen(buf));

    _snprintf(buf, sizeof(buf), "%.1f %%", g_live_cpu);
    SelectObject(hdc, g_hFontStatus);
    SetTextColor(hdc, (g_live_cpu > 80.0) ? RGB(239, 68, 68) : RGB(56, 189, 248));
    TextOutA(hdc, start_x + 2 * (card_w + card_gap) + 12, card_y + 36, buf, (int)strlen(buf));
    _snprintf(buf, sizeof(buf), "EWMA %.1f%%  Z %.2f",
              g_latest_status.cpu_ewma, g_latest_status.cpu_zscore);
    SelectObject(hdc, g_hFontNormal);
    SetTextColor(hdc, RGB(148, 163, 184));
    TextOutA(hdc, start_x + 2 * (card_w + card_gap) + 12, card_y + 58, buf, (int)strlen(buf));

    int bar_x = start_x + 2 * (card_w + card_gap) + 12;
    int bar_y = card_y + 68;
    int bar_w = card_w - 24;
    int bar_h = 10;
    RECT rcBarBg = { bar_x, bar_y, bar_x + bar_w, bar_y + bar_h };
    HBRUSH hBrBarBg = CreateSolidBrush(RGB(15, 23, 42));
    FillRect(hdc, &rcBarBg, hBrBarBg);
    DeleteObject(hBrBarBg);

    int fill_w = (int)((g_live_cpu / 100.0) * bar_w);
    if (fill_w > bar_w) fill_w = bar_w;
    if (fill_w < 0) fill_w = 0;
    if (fill_w > 0) {
        RECT rcBarFill = { bar_x, bar_y, bar_x + fill_w, bar_y + bar_h };
        HBRUSH hBrBarFill = CreateSolidBrush(RGB(56, 189, 248));
        FillRect(hdc, &rcBarFill, hBrBarFill);
        DeleteObject(hBrBarFill);
    }

    _snprintf(buf, sizeof(buf), "%.2f MB", g_live_mem);
    SelectObject(hdc, g_hFontStatus);
    SetTextColor(hdc, RGB(168, 85, 247));
    TextOutA(hdc, start_x + 3 * (card_w + card_gap) + 12, card_y + 36, buf, (int)strlen(buf));

    SelectObject(hdc, g_hFontNormal);
    SetTextColor(hdc, RGB(148, 163, 184));
    TextOutA(hdc, start_x + 3 * (card_w + card_gap) + 12, card_y + 64, "Physical Working Set", 20);

    {
        char anomalies[160];
        format_anomalies(anomalies, sizeof(anomalies),
                         g_status_connected ? g_latest_status.anomaly_flags : 0);
        SelectObject(hdc, g_hFontNormal);
        SetTextColor(hdc, RGB(251, 191, 36));
        TextOutA(hdc, 24, 344, anomalies, (int)strlen(anomalies));
    }

    SelectObject(hdc, g_hFontBold);
    SetTextColor(hdc, RGB(56, 189, 248));
    TextOutA(hdc, 24, 366, "LIVE SUPERVISOR LOG STREAM (NAMED PIPE IPC)", 43);

    SelectObject(hdc, old_font);
    SelectObject(hdc, old_brush);
    SelectObject(hdc, old_pen);
    if (hPenBorder) DeleteObject(hPenBorder);
}

static LRESULT CALLBACK WndProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam) {
    switch (msg) {
        case WM_CREATE: {
            g_hFontTitle = CreateFontA(-20, 0, 0, 0, FW_BOLD, FALSE, FALSE, FALSE,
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

            g_hBrushBg = CreateSolidBrush(RGB(17, 24, 39));
            g_hBrushCard = CreateSolidBrush(RGB(31, 41, 55));
            g_hBrushInput = CreateSolidBrush(RGB(15, 23, 42));
            g_hBrushTerm = CreateSolidBrush(RGB(10, 15, 29));

            g_hEditCmd = CreateWindowExA(WS_EX_CLIENTEDGE, "EDIT", "cmd.exe",
                                         WS_CHILD | WS_VISIBLE | ES_AUTOHSCROLL,
                                         34, 142, 170, 26, hwnd, (HMENU)IDC_EDIT_CMD, g_hInstance, NULL);

            g_hEditArgs = CreateWindowExA(WS_EX_CLIENTEDGE, "EDIT", "/c exit 1",
                                          WS_CHILD | WS_VISIBLE | ES_AUTOHSCROLL,
                                          220, 142, 315, 26, hwnd, (HMENU)IDC_EDIT_ARGS, g_hInstance, NULL);

            g_hEditRestarts = CreateWindowExA(WS_EX_CLIENTEDGE, "EDIT", "3",
                                              WS_CHILD | WS_VISIBLE | ES_AUTOHSCROLL,
                                              550, 142, 95, 26, hwnd, (HMENU)IDC_EDIT_RESTARTS, g_hInstance, NULL);

            g_hEditDelay = CreateWindowExA(WS_EX_CLIENTEDGE, "EDIT", "500",
                                           WS_CHILD | WS_VISIBLE | ES_AUTOHSCROLL,
                                           660, 142, 85, 26, hwnd, (HMENU)IDC_EDIT_DELAY, g_hInstance, NULL);

            g_hBtnStart = CreateWindowA("BUTTON", "Start Supervisor",
                                        WS_CHILD | WS_VISIBLE | BS_PUSHBUTTON,
                                        20, 198, 140, 34, hwnd, (HMENU)IDC_BTN_START, g_hInstance, NULL);

            g_hBtnStop = CreateWindowA("BUTTON", "Stop Supervisor",
                                       WS_CHILD | WS_VISIBLE | BS_PUSHBUTTON,
                                       170, 198, 130, 34, hwnd, (HMENU)IDC_BTN_STOP, g_hInstance, NULL);

            g_hBtnRestart = CreateWindowA("BUTTON", "Restart Child",
                                          WS_CHILD | WS_VISIBLE | BS_PUSHBUTTON,
                                          310, 198, 120, 34, hwnd, (HMENU)IDC_BTN_RESTART, g_hInstance, NULL);

            g_hBtnDemoCrash = CreateWindowA("BUTTON", "⚡ Crash Demo",
                                            WS_CHILD | WS_VISIBLE | BS_PUSHBUTTON,
                                            440, 198, 105, 34, hwnd, (HMENU)IDC_BTN_DEMO_CRASH, g_hInstance, NULL);

            g_hBtnDemoNormal = CreateWindowA("BUTTON", "✅ Clean Exit",
                                             WS_CHILD | WS_VISIBLE | BS_PUSHBUTTON,
                                             555, 198, 100, 34, hwnd, (HMENU)IDC_BTN_DEMO_NORMAL, g_hInstance, NULL);

            g_hBtnDemoCircuit = CreateWindowA("BUTTON", "🛡️ Breaker Demo",
                                              WS_CHILD | WS_VISIBLE | BS_PUSHBUTTON,
                                              665, 198, 110, 34, hwnd, (HMENU)IDC_BTN_DEMO_CIRCUIT, g_hInstance, NULL);

            g_hListLog = CreateWindowExA(WS_EX_CLIENTEDGE, "LISTBOX", "",
                                         WS_CHILD | WS_VISIBLE | WS_VSCROLL | LBS_NOTIFY |
                                         LBS_OWNERDRAWFIXED | LBS_HASSTRINGS,
                                         20, 390, 744, 240, hwnd, (HMENU)IDC_LIST_LOG, g_hInstance, NULL);

            HWND hChild = GetWindow(hwnd, GW_CHILD);
            while (hChild) {
                SendMessageA(hChild, WM_SETFONT, (WPARAM)g_hFontNormal, TRUE);
                hChild = GetNextWindow(hChild, GW_HWNDNEXT);
            }
            SendMessageA(g_hListLog, WM_SETFONT, (WPARAM)g_hFontCode, TRUE);

            if (!g_hFontTitle || !g_hFontBold || !g_hFontNormal || !g_hFontCode ||
                !g_hFontStatus || !g_hBrushBg || !g_hBrushCard || !g_hBrushInput ||
                !g_hBrushTerm || !g_hEditCmd || !g_hEditArgs ||
                !g_hEditRestarts || !g_hEditDelay || !g_hBtnStart || !g_hBtnStop ||
                !g_hBtnRestart || !g_hBtnDemoCrash || !g_hBtnDemoNormal ||
                !g_hBtnDemoCircuit || !g_hListLog ||
                !SetTimer(hwnd, IDC_TIMER_REFRESH, 800, NULL)) return -1;
            return 0;
        }

        case WM_MEASUREITEM: {
            LPMEASUREITEMSTRUCT mis = (LPMEASUREITEMSTRUCT)lParam;
            if (mis->CtlID == IDC_LIST_LOG) {
                mis->itemHeight = 20;
                return TRUE;
            }
            break;
        }

        case WM_DRAWITEM: {
            LPDRAWITEMSTRUCT dis = (LPDRAWITEMSTRUCT)lParam;
            if (dis->CtlID == IDC_LIST_LOG && dis->itemID != (UINT)-1) {
                char text[512];
                SendMessageA(dis->hwndItem, LB_GETTEXT, dis->itemID, (LPARAM)text);

                HBRUSH hBrItem = CreateSolidBrush((dis->itemState & ODS_SELECTED) ?
                                                  RGB(30, 41, 59) : RGB(10, 15, 29));
                HGDIOBJ old_font = GetCurrentObject(dis->hDC, OBJ_FONT);
                FillRect(dis->hDC, &dis->rcItem, hBrItem);
                if (hBrItem) DeleteObject(hBrItem);

                COLORREF col = RGB(226, 232, 240);
                if (strstr(text, "[ERROR]")) {
                    col = RGB(248, 113, 113);
                } else if (strstr(text, "[WARN]")) {
                    col = RGB(251, 191, 36);
                } else if (strstr(text, "[INFO]")) {
                    col = RGB(56, 189, 248);
                }

                SetTextColor(dis->hDC, col);
                SetBkMode(dis->hDC, TRANSPARENT);
                SelectObject(dis->hDC, g_hFontCode);

                RECT rcText = dis->rcItem;
                rcText.left += 8;
                DrawTextA(dis->hDC, text, -1, &rcText, DT_SINGLELINE | DT_VCENTER);
                SelectObject(dis->hDC, old_font);
                return TRUE;
            }
            break;
        }

        case WM_TIMER:
            if (wParam == IDC_TIMER_REFRESH) {
                update_telemetry();
            }
            return 0;

        case WM_COMMAND:
            switch (LOWORD(wParam)) {
                case IDC_BTN_START:
                    trigger_start();
                    break;
                case IDC_BTN_STOP:
                    trigger_stop();
                    break;
                case IDC_BTN_RESTART:
                    trigger_restart();
                    break;
                case IDC_BTN_DEMO_CRASH:
                    trigger_demo_crash();
                    break;
                case IDC_BTN_DEMO_NORMAL:
                    trigger_demo_normal();
                    break;
                case IDC_BTN_DEMO_CIRCUIT:
                    trigger_demo_circuit();
                    break;
            }
            return 0;

        case WM_CTLCOLOREDIT: {
            HDC hdc = (HDC)wParam;
            SetTextColor(hdc, RGB(248, 250, 252));
            SetBkColor(hdc, RGB(15, 23, 42));
            return (LRESULT)g_hBrushInput;
        }

        case WM_CTLCOLORLISTBOX: {
            HDC hdc = (HDC)wParam;
            SetTextColor(hdc, RGB(226, 232, 240));
            SetBkColor(hdc, RGB(10, 15, 29));
            return (LRESULT)g_hBrushTerm;
        }

        case WM_PAINT: {
            PAINTSTRUCT ps;
            HDC hdc = BeginPaint(hwnd, &ps);
            paint_custom_ui(hwnd, hdc);
            EndPaint(hwnd, &ps);
            return 0;
        }

        case WM_DESTROY:
            KillTimer(hwnd, IDC_TIMER_REFRESH);
            if (g_hFontTitle) DeleteObject(g_hFontTitle);
            if (g_hFontBold) DeleteObject(g_hFontBold);
            if (g_hFontNormal) DeleteObject(g_hFontNormal);
            if (g_hFontCode) DeleteObject(g_hFontCode);
            if (g_hFontStatus) DeleteObject(g_hFontStatus);
            if (g_hBrushBg) DeleteObject(g_hBrushBg);
            if (g_hBrushCard) DeleteObject(g_hBrushCard);
            if (g_hBrushInput) DeleteObject(g_hBrushInput);
            if (g_hBrushTerm) DeleteObject(g_hBrushTerm);
            PostQuitMessage(0);
            return 0;
    }

    return DefWindowProcA(hwnd, msg, wParam, lParam);
}

int gui_create_window(HINSTANCE hInstance) {
    WNDCLASSEXA wc;

    g_hInstance = hInstance;

    memset(&wc, 0, sizeof(wc));
    wc.cbSize = sizeof(WNDCLASSEXA);
    wc.lpfnWndProc = WndProc;
    wc.hInstance = hInstance;
    wc.hCursor = LoadCursor(NULL, IDC_ARROW);
    wc.hbrBackground = NULL;
    wc.lpszClassName = "WatchdogModernGUI";
    wc.hIcon = LoadIcon(NULL, IDI_APPLICATION);
    wc.hIconSm = LoadIcon(NULL, IDI_APPLICATION);

    if (!RegisterClassExA(&wc)) {
        return 0;
    }

    g_hMainWnd = CreateWindowExA(
        0,
        "WatchdogModernGUI",
        "Process Restart Watchdog • Modern Resilience Dashboard",
        WS_OVERLAPPED | WS_CAPTION | WS_SYSMENU | WS_MINIMIZEBOX,
        CW_USEDEFAULT, CW_USEDEFAULT,
        800, 680,
        NULL, NULL, hInstance, NULL
    );

    if (!g_hMainWnd) {
        return 0;
    }

    ShowWindow(g_hMainWnd, SW_SHOW);
    UpdateWindow(g_hMainWnd);

    return 1;
}

int gui_run_message_loop(void) {
    MSG msg;

    while (GetMessageA(&msg, NULL, 0, 0) > 0) {
        TranslateMessage(&msg);
        DispatchMessageA(&msg);
    }

    return (int)msg.wParam;
}
