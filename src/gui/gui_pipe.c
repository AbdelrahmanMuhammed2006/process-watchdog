#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <string.h>
#include "gui_pipe.h"

HANDLE gui_pipe_connect(void) {
    HANDLE pipe = CreateFileA(PIPE_NAME, GENERIC_READ | GENERIC_WRITE, 0,
                             NULL, OPEN_EXISTING, 0, NULL);
    if (pipe == INVALID_HANDLE_VALUE && GetLastError() == ERROR_PIPE_BUSY) {
        if (!WaitNamedPipeA(PIPE_NAME, 5000)) return INVALID_HANDLE_VALUE;
        pipe = CreateFileA(PIPE_NAME, GENERIC_READ | GENERIC_WRITE, 0,
                           NULL, OPEN_EXISTING, 0, NULL);
    }
    if (pipe != INVALID_HANDLE_VALUE) {
        DWORD mode = PIPE_READMODE_MESSAGE;
        if (!SetNamedPipeHandleState(pipe, &mode, NULL, NULL)) {
            CloseHandle(pipe);
            return INVALID_HANDLE_VALUE;
        }
    }
    return pipe;
}

int gui_pipe_request_status(HANDLE pipe, WatchdogStatus *status) {
    DWORD written = 0, read_count = 0;
    if (pipe == INVALID_HANDLE_VALUE || !status ||
        !WriteFile(pipe, "STATUS", 6, &written, NULL) || written != 6 ||
        !ReadFile(pipe, status, sizeof(*status), &read_count, NULL) ||
        read_count != sizeof(*status)) return 0;
    status->child_command[sizeof(status->child_command) - 1] = '\0';
    status->last_restart_time[sizeof(status->last_restart_time) - 1] = '\0';
    status->log_tail[sizeof(status->log_tail) - 1] = '\0';
    return 1;
}

int gui_pipe_send_command(HANDLE pipe, const char *command) {
    DWORD written = 0;
    size_t length;
    if (pipe == INVALID_HANDLE_VALUE || !command) return 0;
    length = strlen(command);
    return length <= MAXDWORD &&
           WriteFile(pipe, command, (DWORD)length, &written, NULL) &&
           written == (DWORD)length;
}

void gui_pipe_disconnect(HANDLE pipe) {
    if (pipe != INVALID_HANDLE_VALUE && pipe != NULL) CloseHandle(pipe);
}
