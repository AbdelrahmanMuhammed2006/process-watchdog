#ifndef PROCESS_H
#define PROCESS_H

#define WIN32_LEAN_AND_MEAN
#include <windows.h>

typedef struct {
    HANDLE hProcess;
    HANDLE hThread;
    HANDLE hJob;
    DWORD pid;
    int running;
    ULONGLONG peak_job_memory_bytes;
} ManagedProcess;

int process_start(ManagedProcess *proc, const char *command, const char *args,
                  int memory_limit_enabled, int max_memory_mb,
                  int max_active_processes);
int process_wait(ManagedProcess *proc, DWORD timeout_ms, DWORD *exit_code);
int process_terminate(ManagedProcess *proc);
int process_is_running(ManagedProcess *proc);

#endif
