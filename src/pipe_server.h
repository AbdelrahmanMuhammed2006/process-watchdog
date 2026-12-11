#ifndef PIPE_SERVER_H
#define PIPE_SERVER_H

#define WIN32_LEAN_AND_MEAN
#include <windows.h>

#define PIPE_NAME "\\\\.\\pipe\\WatchdogControlPipe"
#define PIPE_BUF_SIZE 4096

typedef struct {
    char child_command[512];
    DWORD child_pid;
    int child_running;
    int restart_count;
    DWORD last_exit_code;
    char last_restart_time[64];
    double cpu_percent;
    double memory_mb;
    double cpu_ewma;
    double cpu_zscore;
    double memory_growth_mb_per_min;
    unsigned int anomaly_flags;
    int breaker_state;
    char log_tail[2048];
} WatchdogStatus;

HANDLE pipe_server_create(void);
int pipe_server_send_status(HANDLE hPipe, const WatchdogStatus *status);
int pipe_server_read_command(HANDLE hPipe, char *cmd_buf, int buf_size);
void pipe_server_close(HANDLE hPipe);

#endif
