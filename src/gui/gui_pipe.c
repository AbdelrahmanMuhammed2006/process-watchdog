#define _CRT_SECURE_NO_WARNINGS
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "gui_pipe.h"

HANDLE gui_pipe_connect(void) {
    HANDLE hPipe;

    hPipe = CreateFileA(
        PIPE_NAME,
        GENERIC_READ | GENERIC_WRITE,
        0,
        NULL,
        OPEN_EXISTING,
        0,
        NULL
    );

    if (hPipe != INVALID_HANDLE_VALUE) {
        DWORD dwMode = PIPE_READMODE_MESSAGE;
        SetNamedPipeHandleState(hPipe, &dwMode, NULL, NULL);
        return hPipe;
    }

    if (GetLastError() != ERROR_PIPE_BUSY) {
        return INVALID_HANDLE_VALUE;
    }

    if (!WaitNamedPipeA(PIPE_NAME, 5000)) {
        return INVALID_HANDLE_VALUE;
    }

    hPipe = CreateFileA(
        PIPE_NAME,
        GENERIC_READ | GENERIC_WRITE,
        0,
        NULL,
        OPEN_EXISTING,
        0,
        NULL
    );

    if (hPipe != INVALID_HANDLE_VALUE) {
        DWORD dwMode = PIPE_READMODE_MESSAGE;
        SetNamedPipeHandleState(hPipe, &dwMode, NULL, NULL);
    }

    return hPipe;
}

int gui_pipe_request_status(HANDLE hPipe, WatchdogStatus *status) {
    DWORD bytesWritten;
    DWORD bytesRead;
    char buffer[PIPE_BUF_SIZE];
    char *token;
    char *context;
    int field;

    if (!WriteFile(hPipe, "STATUS", 6, &bytesWritten, NULL)) {
        return 0;
    }

    memset(buffer, 0, sizeof(buffer));
    if (!ReadFile(hPipe, buffer, PIPE_BUF_SIZE - 1, &bytesRead, NULL)) {
        return 0;
    }
    buffer[bytesRead] = '\0';

    memset(status, 0, sizeof(WatchdogStatus));

    field = 0;
    token = strtok_s(buffer, "|", &context);
    while (token != NULL) {
        switch (field) {
            case 0:
                strncpy(status->child_command, token, sizeof(status->child_command) - 1);
                break;
            case 1:
                status->child_pid = (DWORD)strtoul(token, NULL, 10);
                break;
            case 2:
                status->child_running = atoi(token);
                break;
            case 3:
                status->restart_count = atoi(token);
                break;
            case 4:
                status->last_exit_code = (DWORD)strtoul(token, NULL, 10);
                break;
            case 5:
                strncpy(status->last_restart_time, token, sizeof(status->last_restart_time) - 1);
                break;
            case 6:
                status->cpu_percent = atof(token);
                break;
            case 7:
                status->memory_mb = atof(token);
                break;
            case 8:
                strncpy(status->log_tail, token, sizeof(status->log_tail) - 1);
                break;
        }
        field++;
        token = strtok_s(NULL, "|", &context);
    }

    return 1;
}

int gui_pipe_send_command(HANDLE hPipe, const char *command) {
    DWORD bytesWritten;

    if (!WriteFile(hPipe, command, (DWORD)strlen(command), &bytesWritten, NULL)) {
        return 0;
    }

    return 1;
}

void gui_pipe_disconnect(HANDLE hPipe) {
    if (hPipe != INVALID_HANDLE_VALUE) {
        CloseHandle(hPipe);
    }
}
