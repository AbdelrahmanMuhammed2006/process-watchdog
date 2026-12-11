#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <string.h>
#include <stdio.h>
#include "gui_pipe.h"

int gui_pipe_resolve_executable(const char *name, char *path, size_t capacity) {
    char module[MAX_PATH];
    char *separator;
    DWORD length;
    int written;
    if (!name || !*name || !path || capacity == 0) return 0;
    length = GetModuleFileNameA(NULL, module, sizeof(module));
    if (!length || length >= sizeof(module)) return 0;
    module[length] = '\0';
    separator = strrchr(module, '\\');
    if (!separator) return 0;
    *separator = '\0';
    written = _snprintf(path, capacity, "%s\\%s", module, name);
    if (written < 0 || (size_t)written >= capacity) {
        path[capacity - 1] = '\0';
        return 0;
    }
    return 1;
}

HANDLE gui_pipe_connect(void) {
    ULONGLONG deadline = GetTickCount64() + 5000;
    HANDLE pipe;
    for (;;) {
        pipe = CreateFileA(PIPE_NAME, GENERIC_READ | GENERIC_WRITE, 0,
                           NULL, OPEN_EXISTING, 0, NULL);
        if (pipe != INVALID_HANDLE_VALUE) break;
        if (GetLastError() != ERROR_PIPE_BUSY) return INVALID_HANDLE_VALUE;
        {
            ULONGLONG now = GetTickCount64();
            DWORD remaining;
            if (now >= deadline) return INVALID_HANDLE_VALUE;
            remaining = (DWORD)(deadline - now);
            if (remaining > 100) remaining = 100;
            WaitNamedPipeA(PIPE_NAME, remaining);
        }
    }
    {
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
    if (status->log_line_count > PIPE_LOG_LINES)
        status->log_line_count = PIPE_LOG_LINES;
    {
        unsigned int i;
        for (i = 0; i < status->log_line_count; i++)
            status->log_lines[i][PIPE_LOG_LINE_SIZE - 1] = '\0';
    }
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

int gui_pipe_try_send_command(const char *command) {
    HANDLE pipe;
    int result;
    if (!command) return 0;
    pipe = CreateFileA(PIPE_NAME, GENERIC_READ | GENERIC_WRITE, 0,
                       NULL, OPEN_EXISTING, 0, NULL);
    if (pipe == INVALID_HANDLE_VALUE) return 0;
    result = gui_pipe_send_command(pipe, command);
    CloseHandle(pipe);
    return result;
}

void gui_pipe_filter_status_logs(WatchdogStatus *status,
                                 unsigned long long after_sequence) {
    unsigned int i, count, retained = 0, tail_start;
    size_t tail_length = 0, write_length = 0;
    if (!status) return;
    count = status->log_line_count;
    if (count > PIPE_LOG_LINES) count = PIPE_LOG_LINES;
    for (i = 0; i < count; i++) {
        unsigned long long sequence = status->log_sequences[i];
        if (sequence <= after_sequence) continue;
        if (retained != i) {
            status->log_sequences[retained] = sequence;
            memcpy(status->log_lines[retained], status->log_lines[i],
                   PIPE_LOG_LINE_SIZE);
        }
        retained++;
    }
    status->log_line_count = retained;
    if (retained < PIPE_LOG_LINES) {
        memset(&status->log_sequences[retained], 0,
               (PIPE_LOG_LINES - retained) * sizeof(status->log_sequences[0]));
        memset(&status->log_lines[retained], 0,
               (PIPE_LOG_LINES - retained) * sizeof(status->log_lines[0]));
    }
    status->log_tail[0] = '\0';
    tail_start = retained;
    while (tail_start > 0) {
        size_t length = strlen(status->log_lines[tail_start - 1]);
        size_t needed = length + (tail_length ? 1 : 0);
        if (needed > sizeof(status->log_tail) - 1 - tail_length) break;
        tail_length += needed;
        tail_start--;
    }
    for (i = tail_start; i < retained; i++) {
        size_t length = strlen(status->log_lines[i]);
        if (write_length) status->log_tail[write_length++] = '\n';
        memcpy(status->log_tail + write_length, status->log_lines[i], length);
        write_length += length;
        status->log_tail[write_length] = '\0';
    }
}

void gui_pipe_clear_status_logs(WatchdogStatus *status) {
    if (!status) return;
    status->log_line_count = 0;
    status->log_tail[0] = '\0';
    memset(status->log_lines, 0, sizeof(status->log_lines));
    memset(status->log_sequences, 0, sizeof(status->log_sequences));
}

void gui_pipe_disconnect(HANDLE pipe) {
    if (pipe != INVALID_HANDLE_VALUE && pipe != NULL) CloseHandle(pipe);
}
