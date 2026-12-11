#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <stdlib.h>
#include <string.h>

static void *g_allocations[4096];
static size_t g_allocation_count;

static void allocate_leak(void) {
    void *block;
    if (g_allocation_count == sizeof(g_allocations) / sizeof(g_allocations[0])) return;
    block = malloc(1024 * 1024);
    if (!block) return;
    memset(block, 0xA5, 1024 * 1024);
    g_allocations[g_allocation_count++] = block;
}

static LRESULT CALLBACK target_window_proc(HWND hwnd, UINT message,
                                            WPARAM wParam, LPARAM lParam) {
    if (message == WM_TIMER) allocate_leak();
    if (message == WM_DESTROY) {
        KillTimer(hwnd, 1);
        PostQuitMessage(0);
        return 0;
    }
    return DefWindowProcA(hwnd, message, wParam, lParam);
}

static int run_window(int leak) {
    WNDCLASSA window_class;
    HWND window;
    MSG message;
    memset(&window_class, 0, sizeof(window_class));
    window_class.lpfnWndProc = target_window_proc;
    window_class.hInstance = GetModuleHandleA(NULL);
    window_class.hCursor = LoadCursorA(NULL, IDC_ARROW);
    window_class.lpszClassName = "WatchdogTestApp";
    if (!RegisterClassA(&window_class)) return 1;
    window = CreateWindowA(window_class.lpszClassName, "Watchdog Test App",
                           WS_OVERLAPPEDWINDOW, CW_USEDEFAULT, CW_USEDEFAULT,
                           640, 420, NULL, NULL, window_class.hInstance, NULL);
    if (!window) return 1;
    ShowWindow(window, SW_SHOW);
    UpdateWindow(window);
    if (leak && !SetTimer(window, 1, 1000, NULL)) {
        DestroyWindow(window);
        return 1;
    }
    while (GetMessageA(&message, NULL, 0, 0) > 0) {
        TranslateMessage(&message);
        DispatchMessageA(&message);
    }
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
        for (;;) {
            Sleep(1000);
            allocate_leak();
        }
    }
    if (delay_ms > 0) Sleep((DWORD)delay_ms);
    return exit_code;
}
