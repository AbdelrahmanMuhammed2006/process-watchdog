#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <string.h>
#include "pipe_server.h"

HANDLE pipe_server_create(void) {
    return CreateNamedPipeA(
        PIPE_NAME,
        PIPE_ACCESS_DUPLEX | FILE_FLAG_OVERLAPPED,
        PIPE_TYPE_MESSAGE | PIPE_READMODE_MESSAGE | PIPE_WAIT,
        1, PIPE_BUF_SIZE, PIPE_BUF_SIZE, 0, NULL);
}

static int finish_operation(HANDLE pipe, OVERLAPPED *operation, BOOL result,
                            DWORD *transferred, DWORD timeout_ms) {
    DWORD error;
    if (result) return 0;
    error = GetLastError();
    if (error != ERROR_IO_PENDING) return -1;
    if (WaitForSingleObject(operation->hEvent, timeout_ms) != WAIT_OBJECT_0) {
        CancelIoEx(pipe, operation);
        GetOverlappedResult(pipe, operation, transferred, TRUE);
        return -1;
    }
    return GetOverlappedResult(pipe, operation, transferred, FALSE) ? 0 : -1;
}

int pipe_server_send_status(HANDLE pipe, const WatchdogStatus *status) {
    OVERLAPPED operation;
    DWORD written = 0;
    int result;
    if (pipe == INVALID_HANDLE_VALUE || !status || sizeof(*status) > PIPE_BUF_SIZE)
        return -1;
    memset(&operation, 0, sizeof(operation));
    operation.hEvent = CreateEventA(NULL, TRUE, FALSE, NULL);
    if (!operation.hEvent) return -1;
    result = finish_operation(pipe, &operation,
                              WriteFile(pipe, status, sizeof(*status), &written, &operation),
                              &written, 1000);
    CloseHandle(operation.hEvent);
    return result == 0 && written == sizeof(*status) ? 0 : -1;
}

int pipe_server_read_command(HANDLE pipe, char *command, int capacity) {
    OVERLAPPED operation;
    DWORD read_count = 0;
    BOOL result;
    int completed;
    if (pipe == INVALID_HANDLE_VALUE || !command || capacity < 2) return -1;
    memset(&operation, 0, sizeof(operation));
    operation.hEvent = CreateEventA(NULL, TRUE, FALSE, NULL);
    if (!operation.hEvent) return -1;
    result = ReadFile(pipe, command, (DWORD)capacity - 1, &read_count, &operation);
    completed = finish_operation(pipe, &operation, result, &read_count, 100);
    if (completed != 0) {
        DWORD error = GetLastError();
        CloseHandle(operation.hEvent);
        return error == ERROR_BROKEN_PIPE || error == ERROR_OPERATION_ABORTED ? 0 : -1;
    }
    CloseHandle(operation.hEvent);
    if (read_count >= (DWORD)capacity) return -1;
    command[read_count] = '\0';
    return read_count ? 1 : 0;
}

void pipe_server_close(HANDLE pipe) {
    if (pipe != INVALID_HANDLE_VALUE && pipe != NULL) {
        DisconnectNamedPipe(pipe);
        CloseHandle(pipe);
    }
}
