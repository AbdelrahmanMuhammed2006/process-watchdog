#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <stdio.h>
#include <string.h>
#include <stdint.h>
#include "process.h"

static void capture_peak_job_memory(ManagedProcess *proc) {
    JOBOBJECT_EXTENDED_LIMIT_INFORMATION info;
    if (!proc->hJob) return;
    memset(&info, 0, sizeof(info));
    if (QueryInformationJobObject(proc->hJob, JobObjectExtendedLimitInformation,
                                  &info, sizeof(info), NULL))
        proc->peak_job_memory_bytes = (ULONGLONG)info.PeakJobMemoryUsed;
}

static void close_process_handles(ManagedProcess *proc) {
    capture_peak_job_memory(proc);
    if (proc->hThread) CloseHandle(proc->hThread);
    if (proc->hProcess) CloseHandle(proc->hProcess);
    if (proc->hJob) CloseHandle(proc->hJob);
    proc->hThread = NULL;
    proc->hProcess = NULL;
    proc->hJob = NULL;
    proc->running = 0;
}

static int append_char(char *buffer, size_t capacity, size_t *length, char value) {
    if (*length + 1 >= capacity) return 0;
    buffer[(*length)++] = value;
    buffer[*length] = '\0';
    return 1;
}

static int append_quoted(char *buffer, size_t capacity, size_t *length, const char *value) {
    size_t slashes = 0;
    if (!append_char(buffer, capacity, length, '"')) return 0;
    while (*value) {
        if (*value == '\\') {
            slashes++;
            value++;
        } else if (*value == '"') {
            while (slashes--) {
                if (!append_char(buffer, capacity, length, '\\') ||
                    !append_char(buffer, capacity, length, '\\')) return 0;
            }
            slashes = 0;
            if (!append_char(buffer, capacity, length, '\\') ||
                !append_char(buffer, capacity, length, '"')) return 0;
            value++;
        } else {
            while (slashes--) {
                if (!append_char(buffer, capacity, length, '\\')) return 0;
            }
            slashes = 0;
            if (!append_char(buffer, capacity, length, *value++)) return 0;
        }
    }
    while (slashes--) {
        if (!append_char(buffer, capacity, length, '\\') ||
            !append_char(buffer, capacity, length, '\\')) return 0;
    }
    return append_char(buffer, capacity, length, '"');
}

int process_start(ManagedProcess *proc, const char *command, const char *args,
                  int memory_limit_enabled, int max_memory_mb,
                  int max_active_processes) {
    STARTUPINFOA si;
    PROCESS_INFORMATION pi;
    JOBOBJECT_EXTENDED_LIMIT_INFORMATION limits;
    char cmdline[2048] = "";
    size_t length = 0;
    if (!proc || !command || !*command) return -1;
    memset(proc, 0, sizeof(*proc));
    memset(&si, 0, sizeof(si));
    memset(&pi, 0, sizeof(pi));
    si.cb = sizeof(si);
    if (!append_quoted(cmdline, sizeof(cmdline), &length, command)) return -1;
    if (args && *args) {
        if (!append_char(cmdline, sizeof(cmdline), &length, ' ') ||
            strlen(args) >= sizeof(cmdline) - length) return -1;
        memcpy(cmdline + length, args, strlen(args) + 1);
    }
    proc->hJob = CreateJobObjectA(NULL, NULL);
    if (!proc->hJob) return -1;
    memset(&limits, 0, sizeof(limits));
    limits.BasicLimitInformation.LimitFlags = JOB_OBJECT_LIMIT_KILL_ON_JOB_CLOSE;
    if (memory_limit_enabled) {
        ULONGLONG bytes;
        if (max_memory_mb <= 0 ||
            (ULONGLONG)max_memory_mb >
                (ULONGLONG)((SIZE_T)-1) / (1024ULL * 1024ULL)) {
            CloseHandle(proc->hJob);
            proc->hJob = NULL;
            return -1;
        }
        bytes = (ULONGLONG)max_memory_mb * 1024ULL * 1024ULL;
        limits.BasicLimitInformation.LimitFlags |= JOB_OBJECT_LIMIT_PROCESS_MEMORY;
        limits.ProcessMemoryLimit = (SIZE_T)bytes;
    }
    if (max_active_processes > 0) {
        limits.BasicLimitInformation.LimitFlags |= JOB_OBJECT_LIMIT_ACTIVE_PROCESS;
        limits.BasicLimitInformation.ActiveProcessLimit = (DWORD)max_active_processes;
    }
    if (!SetInformationJobObject(proc->hJob, JobObjectExtendedLimitInformation,
                                 &limits, sizeof(limits)) ||
        !CreateProcessA(NULL, cmdline, NULL, NULL, FALSE,
                        CREATE_NEW_PROCESS_GROUP | CREATE_NO_WINDOW | CREATE_SUSPENDED,
                        NULL, NULL, &si, &pi)) {
        CloseHandle(proc->hJob);
        proc->hJob = NULL;
        return -1;
    }
    if (!AssignProcessToJobObject(proc->hJob, pi.hProcess) ||
        ResumeThread(pi.hThread) == (DWORD)-1) {
        TerminateProcess(pi.hProcess, 1);
        WaitForSingleObject(pi.hProcess, 1000);
        CloseHandle(pi.hThread);
        CloseHandle(pi.hProcess);
        CloseHandle(proc->hJob);
        proc->hJob = NULL;
        return -1;
    }
    proc->hProcess = pi.hProcess;
    proc->hThread = pi.hThread;
    proc->pid = pi.dwProcessId;
    proc->running = 1;
    return 0;
}

int process_wait(ManagedProcess *proc, DWORD timeout_ms, DWORD *exit_code) {
    DWORD result, code;
    if (!proc || !proc->hProcess) return -1;
    result = WaitForSingleObject(proc->hProcess, timeout_ms);
    if (result == WAIT_TIMEOUT) return 1;
    if (result != WAIT_OBJECT_0) return -1;
    if (!GetExitCodeProcess(proc->hProcess, &code)) {
        close_process_handles(proc);
        return -1;
    }
    if (exit_code) *exit_code = code;
    close_process_handles(proc);
    return 0;
}

typedef struct {
    DWORD pid;
} WindowCloseRequest;

static BOOL CALLBACK close_process_window(HWND window, LPARAM parameter) {
    WindowCloseRequest *request = (WindowCloseRequest *)parameter;
    DWORD pid = 0;
    GetWindowThreadProcessId(window, &pid);
    if (pid == request->pid) PostMessageA(window, WM_CLOSE, 0, 0);
    return TRUE;
}

int process_terminate(ManagedProcess *proc) {
    DWORD wait_result;
    if (!proc || !proc->hProcess) return -1;
    wait_result = WaitForSingleObject(proc->hProcess, 0);
    if (wait_result == WAIT_OBJECT_0) {
        close_process_handles(proc);
        return 0;
    }
    if (wait_result == WAIT_TIMEOUT) {
        WindowCloseRequest request;
        request.pid = proc->pid;
        EnumWindows(close_process_window, (LPARAM)&request);
        GenerateConsoleCtrlEvent(CTRL_BREAK_EVENT, proc->pid);
        wait_result = WaitForSingleObject(proc->hProcess, 1500);
        if (wait_result == WAIT_OBJECT_0) {
            close_process_handles(proc);
            return 0;
        }
    }
    if (!TerminateProcess(proc->hProcess, 1) && proc->hJob)
        TerminateJobObject(proc->hJob, 1);
    wait_result = WaitForSingleObject(proc->hProcess, 1000);
    if (wait_result != WAIT_OBJECT_0 && proc->hJob) {
        TerminateJobObject(proc->hJob, 1);
        wait_result = WaitForSingleObject(proc->hProcess, 1000);
    }
    if (wait_result != WAIT_OBJECT_0) {
        close_process_handles(proc);
        return -1;
    }
    close_process_handles(proc);
    return 0;
}

int process_is_running(ManagedProcess *proc) {
    DWORD result;
    if (!proc || !proc->hProcess) return 0;
    result = WaitForSingleObject(proc->hProcess, 0);
    if (result == WAIT_TIMEOUT) return 1;
    if (result == WAIT_OBJECT_0) {
        proc->running = 0;
        return 0;
    }
    return -1;
}
