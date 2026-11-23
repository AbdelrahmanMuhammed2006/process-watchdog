#ifndef PROCESS_H
#define PROCESS_H

#define WIN32_LEAN_AND_MEAN
#include <windows.h>

typedef struct {
    HANDLE hProcess;
    HANDLE hThread;
    DWORD pid;
    int running;
} ManagedProcess;

int process_start(ManagedProcess *proc, const char *command, const char *args);
int process_wait(ManagedProcess *proc, DWORD timeout_ms, DWORD *exit_code);
int process_terminate(ManagedProcess *proc);
int process_is_running(ManagedProcess *proc);

#endif
