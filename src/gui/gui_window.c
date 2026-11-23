#define _CRT_SECURE_NO_WARNINGS
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <stdio.h>
#include <string.h>
#include "gui_window.h"
#include "gui_pipe.h"

static HWND g_hMainWnd = NULL;
static HINSTANCE g_hInstance = NULL;
static HFONT g_hFont = NULL;
static HBRUSH g_hBgBrush = NULL;

static HWND g_hEditCmd = NULL;
static HWND g_hEditConfig = NULL;
static HWND g_hBtnStart = NULL;
static HWND g_hBtnStop = NULL;
static HWND g_hBtnRestart = NULL;
static HWND g_hStaticStatus = NULL;
static HWND g_hStaticPid = NULL;
static HWND g_hStaticRestarts = NULL;
static HWND g_hStaticExitCode = NULL;
static HWND g_hStaticCpu = NULL;
static HWND g_hStaticMem = NULL;
static HWND g_hListLog = NULL;

static void update_status_display(void) {
    HANDLE hPipe;
    WatchdogStatus status;
    char buf[256];

    hPipe = gui_pipe_connect();
    if (hPipe == INVALID_HANDLE_VALUE) {
        SetWindowTextA(g_hStaticStatus, "Watchdog not running");
        SetWindowTextA(g_hStaticPid, "N/A");
        SetWindowTextA(g_hStaticRestarts, "N/A");
        SetWindowTextA(g_hStaticExitCode, "N/A");
        SetWindowTextA(g_hStaticCpu, "N/A");
        SetWindowTextA(g_hStaticMem, "N/A");
        return;
    }

    if (gui_pipe_request_status(hPipe, &status)) {
        if (status.child_running) {
            SetWindowTextA(g_hStaticStatus, "Running");
        } else if (status.last_exit_code != 0) {
            SetWindowTextA(g_hStaticStatus, "Crashed");
        } else {
            SetWindowTextA(g_hStaticStatus, "Stopped");
        }

        sprintf(buf, "%lu", status.child_pid);
        SetWindowTextA(g_hStaticPid, buf);

        sprintf(buf, "%d", status.restart_count);
        SetWindowTextA(g_hStaticRestarts, buf);

        sprintf(buf, "%lu", status.last_exit_code);
        SetWindowTextA(g_hStaticExitCode, buf);

        sprintf(buf, "%.1f%%", status.cpu_percent);
        SetWindowTextA(g_hStaticCpu, buf);

        sprintf(buf, "%.2f MB", status.memory_mb);
        SetWindowTextA(g_hStaticMem, buf);

        SendMessageA(g_hListLog, LB_RESETCONTENT, 0, 0);
        if (strlen(status.log_tail) > 0) {
            char log_copy[2048];
            char *line;
            char *ctx;
            int count;

            strncpy(log_copy, status.log_tail, sizeof(log_copy) - 1);
            log_copy[sizeof(log_copy) - 1] = '\0';

            line = strtok_s(log_copy, "\n", &ctx);
            while (line != NULL) {
                if (strlen(line) > 0) {
                    SendMessageA(g_hListLog, LB_ADDSTRING, 0, (LPARAM)line);
                }
                line = strtok_s(NULL, "\n", &ctx);
            }

            count = (int)SendMessageA(g_hListLog, LB_GETCOUNT, 0, 0);
            if (count > 0) {
                SendMessageA(g_hListLog, LB_SETTOPINDEX, count - 1, 0);
            }
        }
    } else {
        SetWindowTextA(g_hStaticStatus, "Communication error");
    }

    gui_pipe_disconnect(hPipe);
}

static void handle_start_watchdog(HWND hwnd) {
    char command[512];
    char config[256];
    char cmdline[1024];
    STARTUPINFOA si;
    PROCESS_INFORMATION pi;

    GetWindowTextA(g_hEditCmd, command, sizeof(command));
    GetWindowTextA(g_hEditConfig, config, sizeof(config));

    if (strlen(command) == 0) {
        MessageBoxA(hwnd, "Please enter a command to watch.", "Error", MB_OK | MB_ICONERROR);
        return;
    }

    if (strlen(config) > 0) {
        sprintf(cmdline, "watchdog.exe \"%s\"", config);
    } else {
        sprintf(cmdline, "watchdog.exe --command \"%s\"", command);
    }

    memset(&si, 0, sizeof(si));
    si.cb = sizeof(si);
    memset(&pi, 0, sizeof(pi));

    if (CreateProcessA(NULL, cmdline, NULL, NULL, FALSE, 0, NULL, NULL, &si, &pi)) {
        CloseHandle(pi.hThread);
        CloseHandle(pi.hProcess);
    } else {
        MessageBoxA(hwnd, "Failed to start watchdog process.", "Error", MB_OK | MB_ICONERROR);
    }
}

static void handle_stop_watchdog(void) {
    HANDLE hPipe = gui_pipe_connect();
    if (hPipe == INVALID_HANDLE_VALUE) {
        MessageBoxA(g_hMainWnd, "Cannot connect to watchdog.", "Error", MB_OK | MB_ICONERROR);
        return;
    }
    gui_pipe_send_command(hPipe, "STOP");
    gui_pipe_disconnect(hPipe);
}

static void handle_restart_child(void) {
    HANDLE hPipe = gui_pipe_connect();
    if (hPipe == INVALID_HANDLE_VALUE) {
        MessageBoxA(g_hMainWnd, "Cannot connect to watchdog.", "Error", MB_OK | MB_ICONERROR);
        return;
    }
    gui_pipe_send_command(hPipe, "RESTART");
    gui_pipe_disconnect(hPipe);
}

static LRESULT CALLBACK WndProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam) {
    switch (msg) {
        case WM_CREATE: {
            g_hFont = CreateFontA(
                -14, 0, 0, 0, FW_NORMAL, FALSE, FALSE, FALSE,
                DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS,
                CLEARTYPE_QUALITY, DEFAULT_PITCH | FF_DONTCARE, "Segoe UI"
            );

            g_hBgBrush = CreateSolidBrush(RGB(240, 240, 240));

            CreateWindowA("STATIC", "Command:", WS_CHILD | WS_VISIBLE,
                10, 13, 65, 20, hwnd, NULL, g_hInstance, NULL);

            g_hEditCmd = CreateWindowExA(WS_EX_CLIENTEDGE, "EDIT", "",
                WS_CHILD | WS_VISIBLE | ES_AUTOHSCROLL,
                80, 10, 400, 24, hwnd, (HMENU)IDC_EDIT_CMD, g_hInstance, NULL);

            CreateWindowA("STATIC", "Config:", WS_CHILD | WS_VISIBLE,
                490, 13, 50, 20, hwnd, NULL, g_hInstance, NULL);

            g_hEditConfig = CreateWindowExA(WS_EX_CLIENTEDGE, "EDIT", "",
                WS_CHILD | WS_VISIBLE | ES_AUTOHSCROLL,
                545, 10, 140, 24, hwnd, (HMENU)IDC_EDIT_CONFIG, g_hInstance, NULL);

            g_hBtnStart = CreateWindowA("BUTTON", "Start Watchdog",
                WS_CHILD | WS_VISIBLE | BS_PUSHBUTTON,
                10, 45, 130, 30, hwnd, (HMENU)IDC_BTN_START, g_hInstance, NULL);

            g_hBtnStop = CreateWindowA("BUTTON", "Stop Watchdog",
                WS_CHILD | WS_VISIBLE | BS_PUSHBUTTON,
                150, 45, 130, 30, hwnd, (HMENU)IDC_BTN_STOP, g_hInstance, NULL);

            g_hBtnRestart = CreateWindowA("BUTTON", "Restart Child",
                WS_CHILD | WS_VISIBLE | BS_PUSHBUTTON,
                290, 45, 130, 30, hwnd, (HMENU)IDC_BTN_RESTART, g_hInstance, NULL);

            CreateWindowA("BUTTON", "Process Status",
                WS_CHILD | WS_VISIBLE | BS_GROUPBOX,
                10, 85, 670, 145, hwnd, NULL, g_hInstance, NULL);

            CreateWindowA("STATIC", "Status:", WS_CHILD | WS_VISIBLE,
                25, 108, 55, 20, hwnd, NULL, g_hInstance, NULL);
            g_hStaticStatus = CreateWindowA("STATIC", "Unknown",
                WS_CHILD | WS_VISIBLE | SS_LEFT,
                85, 108, 200, 20, hwnd, (HMENU)IDC_STATIC_STATUS, g_hInstance, NULL);

            CreateWindowA("STATIC", "PID:", WS_CHILD | WS_VISIBLE,
                25, 133, 55, 20, hwnd, NULL, g_hInstance, NULL);
            g_hStaticPid = CreateWindowA("STATIC", "N/A",
                WS_CHILD | WS_VISIBLE | SS_LEFT,
                85, 133, 200, 20, hwnd, (HMENU)IDC_STATIC_PID, g_hInstance, NULL);

            CreateWindowA("STATIC", "Restarts:", WS_CHILD | WS_VISIBLE,
                25, 158, 60, 20, hwnd, NULL, g_hInstance, NULL);
            g_hStaticRestarts = CreateWindowA("STATIC", "N/A",
                WS_CHILD | WS_VISIBLE | SS_LEFT,
                85, 158, 200, 20, hwnd, (HMENU)IDC_STATIC_RESTARTS, g_hInstance, NULL);

            CreateWindowA("STATIC", "Last Exit Code:", WS_CHILD | WS_VISIBLE,
                320, 108, 100, 20, hwnd, NULL, g_hInstance, NULL);
            g_hStaticExitCode = CreateWindowA("STATIC", "N/A",
                WS_CHILD | WS_VISIBLE | SS_LEFT,
                425, 108, 200, 20, hwnd, (HMENU)IDC_STATIC_EXITCODE, g_hInstance, NULL);

            CreateWindowA("STATIC", "CPU:", WS_CHILD | WS_VISIBLE,
                320, 133, 100, 20, hwnd, NULL, g_hInstance, NULL);
            g_hStaticCpu = CreateWindowA("STATIC", "N/A",
                WS_CHILD | WS_VISIBLE | SS_LEFT,
                425, 133, 200, 20, hwnd, (HMENU)IDC_STATIC_CPU, g_hInstance, NULL);

            CreateWindowA("STATIC", "Memory:", WS_CHILD | WS_VISIBLE,
                320, 158, 100, 20, hwnd, NULL, g_hInstance, NULL);
            g_hStaticMem = CreateWindowA("STATIC", "N/A",
                WS_CHILD | WS_VISIBLE | SS_LEFT,
                425, 158, 200, 20, hwnd, (HMENU)IDC_STATIC_MEM, g_hInstance, NULL);

            CreateWindowA("BUTTON", "Restart Log",
                WS_CHILD | WS_VISIBLE | BS_GROUPBOX,
                10, 240, 670, 265, hwnd, NULL, g_hInstance, NULL);

            g_hListLog = CreateWindowExA(WS_EX_CLIENTEDGE, "LISTBOX", "",
                WS_CHILD | WS_VISIBLE | WS_VSCROLL | LBS_NOSEL | LBS_HASSTRINGS,
                20, 260, 650, 230, hwnd, (HMENU)IDC_LIST_LOG, g_hInstance, NULL);

            SendMessageA(g_hEditCmd, WM_SETFONT, (WPARAM)g_hFont, TRUE);
            SendMessageA(g_hEditConfig, WM_SETFONT, (WPARAM)g_hFont, TRUE);
            SendMessageA(g_hBtnStart, WM_SETFONT, (WPARAM)g_hFont, TRUE);
            SendMessageA(g_hBtnStop, WM_SETFONT, (WPARAM)g_hFont, TRUE);
            SendMessageA(g_hBtnRestart, WM_SETFONT, (WPARAM)g_hFont, TRUE);
            SendMessageA(g_hStaticStatus, WM_SETFONT, (WPARAM)g_hFont, TRUE);
            SendMessageA(g_hStaticPid, WM_SETFONT, (WPARAM)g_hFont, TRUE);
            SendMessageA(g_hStaticRestarts, WM_SETFONT, (WPARAM)g_hFont, TRUE);
            SendMessageA(g_hStaticExitCode, WM_SETFONT, (WPARAM)g_hFont, TRUE);
            SendMessageA(g_hStaticCpu, WM_SETFONT, (WPARAM)g_hFont, TRUE);
            SendMessageA(g_hStaticMem, WM_SETFONT, (WPARAM)g_hFont, TRUE);
            SendMessageA(g_hListLog, WM_SETFONT, (WPARAM)g_hFont, TRUE);

            {
                HWND hChild = GetWindow(hwnd, GW_CHILD);
                while (hChild) {
                    char cls[32];
                    GetClassNameA(hChild, cls, sizeof(cls));
                    if (strcmp(cls, "Static") == 0 || strcmp(cls, "Button") == 0) {
                        SendMessageA(hChild, WM_SETFONT, (WPARAM)g_hFont, TRUE);
                    }
                    hChild = GetNextWindow(hChild, GW_HWNDNEXT);
                }
            }

            SetTimer(hwnd, IDC_TIMER_REFRESH, 1000, NULL);
            return 0;
        }

        case WM_TIMER:
            if (wParam == IDC_TIMER_REFRESH) {
                update_status_display();
            }
            return 0;

        case WM_COMMAND:
            switch (LOWORD(wParam)) {
                case IDC_BTN_START:
                    handle_start_watchdog(hwnd);
                    break;
                case IDC_BTN_STOP:
                    handle_stop_watchdog();
                    break;
                case IDC_BTN_RESTART:
                    handle_restart_child();
                    break;
            }
            return 0;

        case WM_CTLCOLORSTATIC: {
            HDC hdc = (HDC)wParam;
            SetBkColor(hdc, RGB(240, 240, 240));
            return (LRESULT)g_hBgBrush;
        }

        case WM_DESTROY:
            KillTimer(hwnd, IDC_TIMER_REFRESH);
            if (g_hFont) {
                DeleteObject(g_hFont);
            }
            if (g_hBgBrush) {
                DeleteObject(g_hBgBrush);
            }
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
    wc.hbrBackground = (HBRUSH)(COLOR_BTNFACE + 1);
    wc.lpszClassName = "WatchdogGUI";
    wc.hIcon = LoadIcon(NULL, IDI_APPLICATION);
    wc.hIconSm = LoadIcon(NULL, IDI_APPLICATION);

    if (!RegisterClassExA(&wc)) {
        return 0;
    }

    g_hMainWnd = CreateWindowExA(
        0,
        "WatchdogGUI",
        "Process Restart Watchdog",
        WS_OVERLAPPEDWINDOW & ~WS_THICKFRAME & ~WS_MAXIMIZEBOX,
        CW_USEDEFAULT, CW_USEDEFAULT,
        700, 550,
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
