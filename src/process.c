#define _CRT_SECURE_NO_WARNINGS
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <stdio.h>
#include <string.h>
#include "process.h"

int process_start(ManagedProcess *proc, const char *command, const char *args) {
    STARTUPINFOA si;
    PROCESS_INFORMATION pi;

    memset(&si, 0, sizeof(si));
    si.cb = sizeof(si);
    memset(&pi, 0, sizeof(pi));
    memset(proc, 0, sizeof(ManagedProcess));

    char cmdline[1024];
    if (args && args[0] != '\0') {
        _snprintf(cmdline, sizeof(cmdline), "%s %s", command, args);
    } else {
        _snprintf(cmdline, sizeof(cmdline), "%s", command);
    }
    cmdline[sizeof(cmdline) - 1] = '\0';

    if (!CreateProcessA(NULL, cmdline, NULL, NULL, FALSE, 0, NULL, NULL, &si, &pi)) {
        return -1;
    }

    proc->hProcess = pi.hProcess;
    proc->hThread = pi.hThread;
    proc->pid = pi.dwProcessId;
    proc->running = 1;

    return 0;
}

int process_wait(ManagedProcess *proc, DWORD timeout_ms, DWORD *exit_code) {
    if (!proc->hProcess) {
        return -1;
    }

    DWORD result = WaitForSingleObject(proc->hProcess, timeout_ms);

    if (result == WAIT_OBJECT_0) {
        DWORD code = 0;
        GetExitCodeProcess(proc->hProcess, &code);
        if (exit_code) {
            *exit_code = code;
        }
        proc->running = 0;
        CloseHandle(proc->hProcess);
        CloseHandle(proc->hThread);
        proc->hProcess = NULL;
        proc->hThread = NULL;
        return 0;
    } else if (result == WAIT_TIMEOUT) {
        return 1;
    }

    return -1;
}

int process_terminate(ManagedProcess *proc) {
    if (!proc->hProcess) {
        return -1;
    }

    if (!TerminateProcess(proc->hProcess, 1)) {
        return -1;
    }

    WaitForSingleObject(proc->hProcess, 5000);

    CloseHandle(proc->hProcess);
    CloseHandle(proc->hThread);
    proc->hProcess = NULL;
    proc->hThread = NULL;
    proc->running = 0;

    return 0;
}

int process_is_running(ManagedProcess *proc) {
    if (!proc->hProcess) {
        return 0;
    }

    DWORD result = WaitForSingleObject(proc->hProcess, 0);
    if (result == WAIT_OBJECT_0) {
        proc->running = 0;
        return 0;
    }

    return 1;
}
