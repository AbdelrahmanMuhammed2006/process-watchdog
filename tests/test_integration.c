#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <stdio.h>
#include <string.h>
#include "test.h"
#include "../src/backoff.h"
#include "../src/gui/gui_pipe.h"

int test_integration(void) {
    STARTUPINFOA startup;
    PROCESS_INFORMATION process;
    WatchdogStatus status;
    char watchdog_path[MAX_PATH], target_path[MAX_PATH], build_directory[MAX_PATH];
    char command_line[2048], *separator;
    DWORD exit_code = 0;
    HANDLE pipe = INVALID_HANDLE_VALUE;
    int observed = 0, i;
    memset(&status, 0, sizeof(status));
    if (!GetFullPathNameA("build\\watchdog.exe", MAX_PATH, watchdog_path, NULL) ||
        !GetFullPathNameA("build\\dummy_target.exe", MAX_PATH, target_path, NULL))
        return 1;
    if (strlen(watchdog_path) >= sizeof(build_directory)) return 1;
    strcpy(build_directory, watchdog_path);
    separator = strrchr(build_directory, '\\');
    if (!separator) return 1;
    *separator = '\0';
    _snprintf(command_line, sizeof(command_line),
              "\"%s\" --command \"%s\" --args \"--exit-code 1 --sleep 100\" --max-restarts 10 --delay 25",
              watchdog_path, target_path);
    command_line[sizeof(command_line) - 1] = '\0';
    memset(&startup, 0, sizeof(startup));
    startup.cb = sizeof(startup);
    memset(&process, 0, sizeof(process));
    if (!CreateProcessA(watchdog_path, command_line, NULL, NULL, FALSE,
                        CREATE_NO_WINDOW, NULL, build_directory, &startup, &process)) return 1;
    for (i = 0; i < 200 && !observed; i++) {
        pipe = gui_pipe_connect();
        if (pipe != INVALID_HANDLE_VALUE) {
            observed = gui_pipe_request_status(pipe, &status) &&
                       status.child_command[0] != '\0' &&
                       status.breaker_state == CIRCUIT_OPEN;
            gui_pipe_disconnect(pipe);
            pipe = INVALID_HANDLE_VALUE;
        }
        if (!observed) Sleep(50);
    }
    if (observed) {
        pipe = gui_pipe_connect();
        if (pipe == INVALID_HANDLE_VALUE) {
            fprintf(stderr, "integration: CLEAR_LOGS pipe connect failed (%lu)\n",
                    (unsigned long)GetLastError());
            TerminateProcess(process.hProcess, 1);
            WaitForSingleObject(process.hProcess, 1000);
            CloseHandle(process.hThread);
            CloseHandle(process.hProcess);
            return 1;
        }
        if (!gui_pipe_send_command(pipe, "CLEAR_LOGS")) {
            fprintf(stderr, "integration: CLEAR_LOGS write failed (%lu)\n",
                    (unsigned long)GetLastError());
            if (pipe != INVALID_HANDLE_VALUE) gui_pipe_disconnect(pipe);
            TerminateProcess(process.hProcess, 1);
            WaitForSingleObject(process.hProcess, 1000);
            CloseHandle(process.hThread);
            CloseHandle(process.hProcess);
            return 1;
        }
        gui_pipe_disconnect(pipe);
        Sleep(50);
        pipe = gui_pipe_connect();
        if (pipe == INVALID_HANDLE_VALUE || !gui_pipe_request_status(pipe, &status) ||
            status.log_tail[0] != '\0') {
            fprintf(stderr, "integration: CLEAR_LOGS status not empty (%s)\n",
                    pipe != INVALID_HANDLE_VALUE && status.log_tail[0] ? status.log_tail : "unavailable");
            if (pipe != INVALID_HANDLE_VALUE) gui_pipe_disconnect(pipe);
            TerminateProcess(process.hProcess, 1);
            WaitForSingleObject(process.hProcess, 1000);
            CloseHandle(process.hThread);
            CloseHandle(process.hProcess);
            return 1;
        }
        gui_pipe_disconnect(pipe);
    }
    if (WaitForSingleObject(process.hProcess, 20000) != WAIT_OBJECT_0) {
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
