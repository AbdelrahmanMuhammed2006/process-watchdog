#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <stdio.h>
#include <string.h>
#include "test.h"
#include "../src/gui/gui_pipe.h"

int test_integration(void) {
    STARTUPINFOA startup;
    PROCESS_INFORMATION process;
    WatchdogStatus status;
    char watchdog_path[MAX_PATH], target_path[MAX_PATH], command_line[2048];
    DWORD exit_code = 0;
    HANDLE pipe = INVALID_HANDLE_VALUE;
    int observed = 0, i;
    if (!GetFullPathNameA("build\\watchdog.exe", MAX_PATH, watchdog_path, NULL) ||
        !GetFullPathNameA("build\\dummy_target.exe", MAX_PATH, target_path, NULL))
        return 1;
    _snprintf(command_line, sizeof(command_line),
              "\"%s\" --command \"%s\" --args \"--exit-code 1 --sleep 2500\" --max-restarts 2 --delay 50",
              watchdog_path, target_path);
    command_line[sizeof(command_line) - 1] = '\0';
    memset(&startup, 0, sizeof(startup));
    startup.cb = sizeof(startup);
    memset(&process, 0, sizeof(process));
    if (!CreateProcessA(watchdog_path, command_line, NULL, NULL, FALSE,
                        CREATE_NO_WINDOW, NULL, NULL, &startup, &process)) return 1;
    for (i = 0; i < 100 && !observed; i++) {
        pipe = gui_pipe_connect();
        if (pipe != INVALID_HANDLE_VALUE) {
            observed = gui_pipe_request_status(pipe, &status) &&
                       status.child_command[0] != '\0' &&
                       status.restart_count >= 1;
            gui_pipe_disconnect(pipe);
            pipe = INVALID_HANDLE_VALUE;
        }
        if (!observed) Sleep(50);
    }
    if (WaitForSingleObject(process.hProcess, 10000) != WAIT_OBJECT_0) {
        TerminateProcess(process.hProcess, 1);
        WaitForSingleObject(process.hProcess, 1000);
        CloseHandle(process.hThread);
        CloseHandle(process.hProcess);
        return 1;
    }
    if (!GetExitCodeProcess(process.hProcess, &exit_code)) {
        CloseHandle(process.hThread);
        CloseHandle(process.hProcess);
        return 1;
    }
    CloseHandle(process.hThread);
    CloseHandle(process.hProcess);
    return observed && exit_code != 0 ? 0 : 1;
}
