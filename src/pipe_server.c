#define _CRT_SECURE_NO_WARNINGS
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <stdio.h>
#include <string.h>
#include "pipe_server.h"

HANDLE pipe_server_create(void) {
    HANDLE hPipe = CreateNamedPipeA(
        PIPE_NAME,
        PIPE_ACCESS_DUPLEX | FILE_FLAG_OVERLAPPED,
        PIPE_TYPE_MESSAGE | PIPE_READMODE_MESSAGE | PIPE_WAIT,
        1,
        PIPE_BUF_SIZE,
        PIPE_BUF_SIZE,
        0,
        NULL
    );

    if (hPipe == INVALID_HANDLE_VALUE) {
        return INVALID_HANDLE_VALUE;
    }

    return hPipe;
}

int pipe_server_send_status(HANDLE hPipe, const WatchdogStatus *status) {
    if (hPipe == INVALID_HANDLE_VALUE || !status) {
        return -1;
    }

    char buf[PIPE_BUF_SIZE];
    int len = _snprintf(buf, sizeof(buf),
        "%s|%lu|%d|%d|%lu|%s|%.2f|%.2f|%s",
        status->child_command,
        (unsigned long)status->child_pid,
        status->child_running,
        status->restart_count,
        (unsigned long)status->last_exit_code,
        status->last_restart_time,
        status->cpu_percent,
        status->memory_mb,
        status->log_tail
    );

    if (len < 0) {
        return -1;
    }

    DWORD written = 0;
    OVERLAPPED ol;
    memset(&ol, 0, sizeof(ol));
    ol.hEvent = CreateEvent(NULL, TRUE, FALSE, NULL);

    if (!ol.hEvent) {
        return -1;
    }

    BOOL result = WriteFile(hPipe, buf, (DWORD)len, &written, &ol);

    if (!result) {
        if (GetLastError() == ERROR_IO_PENDING) {
            WaitForSingleObject(ol.hEvent, 1000);
            GetOverlappedResult(hPipe, &ol, &written, FALSE);
        } else {
            CloseHandle(ol.hEvent);
            return -1;
        }
    }

    CloseHandle(ol.hEvent);
    return 0;
}

int pipe_server_read_command(HANDLE hPipe, char *cmd_buf, int buf_size) {
    if (hPipe == INVALID_HANDLE_VALUE || !cmd_buf || buf_size <= 0) {
        return -1;
    }

    OVERLAPPED ol;
    memset(&ol, 0, sizeof(ol));
    ol.hEvent = CreateEvent(NULL, TRUE, FALSE, NULL);

    if (!ol.hEvent) {
        return -1;
    }

    DWORD bytesRead = 0;
    BOOL result = ReadFile(hPipe, cmd_buf, (DWORD)(buf_size - 1), &bytesRead, &ol);

    if (!result) {
        DWORD err = GetLastError();
        if (err == ERROR_IO_PENDING) {
            DWORD wait = WaitForSingleObject(ol.hEvent, 100);
            if (wait == WAIT_OBJECT_0) {
                GetOverlappedResult(hPipe, &ol, &bytesRead, FALSE);
            } else {
                CancelIo(hPipe);
                CloseHandle(ol.hEvent);
                return 0;
            }
        } else {
            CloseHandle(ol.hEvent);
            return (err == ERROR_BROKEN_PIPE) ? 0 : -1;
        }
    }

    CloseHandle(ol.hEvent);

    if (bytesRead > 0) {
        cmd_buf[bytesRead] = '\0';
        return 1;
    }

    return 0;
}

void pipe_server_close(HANDLE hPipe) {
    if (hPipe != INVALID_HANDLE_VALUE) {
        DisconnectNamedPipe(hPipe);
        CloseHandle(hPipe);
    }
}
