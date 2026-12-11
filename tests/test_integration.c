#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <stdio.h>
#include <string.h>
#include "test.h"
#include "../src/backoff.h"
#include "../src/gui/gui_pipe.h"

static int test_log_snapshot_filter(void) {
    WatchdogStatus status;
    memset(&status, 0, sizeof(status));
    status.log_sequence = 3;
    status.log_line_count = 3;
    status.log_sequences[0] = 1;
    status.log_sequences[1] = 2;
    status.log_sequences[2] = 3;
    strcpy(status.log_lines[0], "cleared one");
    strcpy(status.log_lines[1], "cleared two");
    strcpy(status.log_lines[2], "new log");
    strcpy(status.log_tail, "stale log tail");
    gui_pipe_filter_status_logs(&status, 2);
    if (status.log_line_count != 1 || status.log_sequences[0] != 3 ||
        strcmp(status.log_lines[0], "new log") != 0 ||
        strcmp(status.log_tail, "new log") != 0) return 1;
    gui_pipe_filter_status_logs(&status, 3);
    if (status.log_line_count != 0 || status.log_tail[0] != '\0') return 1;
    status.log_line_count = 1;
    strcpy(status.log_lines[0], "cached");
    strcpy(status.log_tail, "cached");
    gui_pipe_clear_status_logs(&status);
    return status.log_line_count != 0 || status.log_tail[0] != '\0' ||
           status.log_sequence != 3;
}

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
    if (test_log_snapshot_filter()) return 1;
    if (!gui_pipe_resolve_executable("watchdog.exe", watchdog_path, sizeof(watchdog_path)) ||
        !gui_pipe_resolve_executable("dummy_target.exe", target_path, sizeof(target_path)))
        return 1;
    if (strlen(watchdog_path) >= sizeof(build_directory)) return 1;
    strcpy(build_directory, watchdog_path);
    separator = strrchr(build_directory, '\\');
    if (!separator) return 1;
    *separator = '\0';
    _snprintf(command_line, sizeof(command_line),
              "\"%s\" --command \"%s\" --args \"--exit-code 1 --sleep 100\" --max-restarts 10 --delay 25 --job-memory-limit --max-processes 1",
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
                       status.log_line_count > 0 &&
                       status.log_sequence >= status.log_line_count &&
                       status.child_mttr_ms > 0 &&
                       status.peak_job_memory_bytes > 0 &&
                       strstr(status.log_tail, "APP_CRASH") != NULL &&
                       status.log_sequences[status.log_line_count - 1] ==
                           status.log_sequence &&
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
    if (!observed || exit_code == 0) return 1;

    Sleep(100);
    _snprintf(command_line, sizeof(command_line),
              "\"%s\" --command \"%s\" --args \"--exit-code 0 --sleep 50\" --max-restarts 3 --delay 25 --restart-on-clean-exit",
              watchdog_path, target_path);
    command_line[sizeof(command_line) - 1] = '\0';
    memset(&process, 0, sizeof(process));
    if (!CreateProcessA(watchdog_path, command_line, NULL, NULL, FALSE,
                        CREATE_NO_WINDOW, NULL, build_directory, &startup, &process))
        return 1;
    observed = 0;
    for (i = 0; i < 100 && !observed; i++) {
        pipe = gui_pipe_connect();
        if (pipe != INVALID_HANDLE_VALUE) {
            observed = gui_pipe_request_status(pipe, &status) &&
                       status.restart_count >= 1 && status.last_exit_code == 0;
            gui_pipe_disconnect(pipe);
        }
        if (!observed) Sleep(50);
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
    if (!observed || exit_code == 0) return 1;

    Sleep(100);
    _snprintf(command_line, sizeof(command_line),
              "\"%s\" --command \"%s\" --args \"--exit-code 0 --sleep 50\" --max-restarts 2 --delay 25",
              watchdog_path, target_path);
    command_line[sizeof(command_line) - 1] = '\0';
    memset(&process, 0, sizeof(process));
    if (!CreateProcessA(watchdog_path, command_line, NULL, NULL, FALSE,
                        CREATE_NO_WINDOW, NULL, build_directory, &startup, &process))
        return 1;
    observed = 0;
    for (i = 0; i < 100 && !observed; i++) {
        pipe = gui_pipe_connect();
        if (pipe != INVALID_HANDLE_VALUE) {
            observed = gui_pipe_request_status(pipe, &status) &&
                       status.last_exit_code == 0 && !status.child_running;
            gui_pipe_disconnect(pipe);
        }
        if (!observed) Sleep(50);
    }
    if (WaitForSingleObject(process.hProcess, 5000) != WAIT_OBJECT_0) {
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
    return observed && exit_code == 0 ? 0 : 1;
}
