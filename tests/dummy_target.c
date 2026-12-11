#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define APP_TIMER 1
#define APP_CRASH_BUTTON 2001
#define MAX_LEAK_BLOCKS 256

static HINSTANCE g_instance;
static HBRUSH g_background, g_crash_brush;
static ULONGLONG g_started_at;
static int g_leak_enabled;
static void *g_allocations[MAX_LEAK_BLOCKS];
static size_t g_allocation_count;

static void allocate_leak(void) {
    void *block;
    if (g_allocation_count >= MAX_LEAK_BLOCKS) return;
    block = malloc(1024 * 1024);
    if (!block) return;
    memset(block, 0xA5, 1024 * 1024);
    g_allocations[g_allocation_count++] = block;
}

static void dock_window(HWND hwnd) {
    HWND dashboard = FindWindowA("WatchdogModernGUI", "Process Restart Watchdog");
    RECT main_rect, bounds;
    int x = 24, y = 30, width = 360, height = 260;
    int screen_width = GetSystemMetrics(SM_CXSCREEN);
    int screen_height = GetSystemMetrics(SM_CYSCREEN);
    if (dashboard && GetWindowRect(dashboard, &main_rect)) {
        x = main_rect.right + 14;
        y = main_rect.top;
    }
    if (x + width > screen_width) x = screen_width - width;
    if (y + height > screen_height) y = screen_height - height;
    if (x < 0) x = 0;
    if (y < 0) y = 0;
    bounds.left = x;
    bounds.top = y;
    bounds.right = x + width;
    bounds.bottom = y + height;
    SetWindowPos(hwnd, HWND_TOP, bounds.left, bounds.top, width, height,
                 SWP_SHOWWINDOW);
}

static LRESULT CALLBACK app_window_proc(HWND hwnd, UINT message,
                                         WPARAM wParam, LPARAM lParam) {
    switch (message) {
        case WM_CREATE:
            CreateWindowA("BUTTON", "Simulate Crash (Exit 1)",
                WS_CHILD | WS_VISIBLE | BS_PUSHBUTTON,
                72, 174, 216, 36, hwnd, (HMENU)APP_CRASH_BUTTON,
                g_instance, NULL);
            SetTimer(hwnd, APP_TIMER, 1000, NULL);
            return 0;
        case WM_TIMER:
            if (wParam == APP_TIMER) {
                if (g_leak_enabled) allocate_leak();
                InvalidateRect(hwnd, NULL, FALSE);
            }
            return 0;
        case WM_COMMAND:
            if (LOWORD(wParam) == APP_CRASH_BUTTON) ExitProcess(1);
            return 0;
        case WM_CTLCOLORBTN:
            SetTextColor((HDC)wParam, RGB(255, 255, 255));
            SetBkColor((HDC)wParam, RGB(185, 28, 28));
            return (LRESULT)g_crash_brush;
        case WM_ERASEBKGND: {
            RECT client = {0, 0, 360, 260};
            FillRect((HDC)wParam, &client, g_background);
            return 1;
        }
        case WM_PAINT: {
            PAINTSTRUCT paint;
            char text[128];
            ULONGLONG seconds = (GetTickCount64() - g_started_at) / 1000;
            HDC dc = BeginPaint(hwnd, &paint);
            SetBkMode(dc, TRANSPARENT);
            SetTextColor(dc, RGB(226, 232, 240));
            _snprintf(text, sizeof(text), "PID: %lu", (unsigned long)GetCurrentProcessId());
            TextOutA(dc, 28, 44, text, (int)strlen(text));
            _snprintf(text, sizeof(text), "Uptime: %llu seconds",
                      (unsigned long long)seconds);
            TextOutA(dc, 28, 78, text, (int)strlen(text));
            EndPaint(hwnd, &paint);
            return 0;
        }
        case WM_DESTROY:
            KillTimer(hwnd, APP_TIMER);
            PostQuitMessage(0);
            return 0;
        default:
            return DefWindowProcA(hwnd, message, wParam, lParam);
    }
}

static int run_window(int leak) {
    WNDCLASSA window_class;
    HWND window;
    MSG message;
    g_instance = GetModuleHandleA(NULL);
    g_leak_enabled = leak;
    g_started_at = GetTickCount64();
    g_background = CreateSolidBrush(RGB(30, 41, 59));
    g_crash_brush = CreateSolidBrush(RGB(185, 28, 28));
    memset(&window_class, 0, sizeof(window_class));
    window_class.lpfnWndProc = app_window_proc;
    window_class.hInstance = g_instance;
    window_class.hCursor = LoadCursorA(NULL, IDC_ARROW);
    window_class.hbrBackground = g_background;
    window_class.lpszClassName = "WatchdogTestApp";
    if (!g_background || !g_crash_brush || !RegisterClassA(&window_class)) return 1;
    window = CreateWindowA(window_class.lpszClassName, "Watchdog Test App",
                           WS_OVERLAPPEDWINDOW, CW_USEDEFAULT, CW_USEDEFAULT,
                           360, 260, NULL, NULL, g_instance, NULL);
    if (!window) return 1;
    dock_window(window);
    UpdateWindow(window);
    while (GetMessageA(&message, NULL, 0, 0) > 0) {
        TranslateMessage(&message);
        DispatchMessageA(&message);
    }
    DeleteObject(g_background);
    DeleteObject(g_crash_brush);
    return 0;
}

int main(int argc, char **argv) {
    int exit_code = 1, delay_ms = 0, gui_window = 0, leak = 0, i;
    for (i = 1; i < argc; i++) {
        if (strcmp(argv[i], "--exit-code") == 0 && i + 1 < argc)
            exit_code = atoi(argv[++i]);
        else if (strcmp(argv[i], "--sleep") == 0 && i + 1 < argc)
            delay_ms = atoi(argv[++i]);
        else if (strcmp(argv[i], "--gui-window") == 0)
            gui_window = 1;
        else if (strcmp(argv[i], "--leak") == 0)
            leak = 1;
    }
    if (gui_window) return run_window(leak);
    if (leak) {
        while (g_allocation_count < MAX_LEAK_BLOCKS) {
            Sleep(1000);
            allocate_leak();
        }
        for (;;) Sleep(1000);
    }
    if (delay_ms > 0) Sleep((DWORD)delay_ms);
    return exit_code;
}
