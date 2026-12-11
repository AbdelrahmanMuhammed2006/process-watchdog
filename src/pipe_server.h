#ifndef PIPE_SERVER_H
#define PIPE_SERVER_H

#define WIN32_LEAN_AND_MEAN
#include <windows.h>

#define PIPE_NAME "\\\\.\\pipe\\WatchdogControlPipe"
#define PIPE_LOG_LINES 100
#define PIPE_LOG_LINE_SIZE 256
#define PIPE_BUF_SIZE 32768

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
    ULONGLONG child_mttr_ms;
    ULONGLONG peak_job_memory_bytes;
    char log_tail[2048];
    unsigned int log_line_count;
    unsigned long long log_sequence;
    unsigned long long log_sequences[PIPE_LOG_LINES];
    char log_lines[PIPE_LOG_LINES][PIPE_LOG_LINE_SIZE];
} WatchdogStatus;

HANDLE pipe_server_create(void);
int pipe_server_send_status(HANDLE hPipe, const WatchdogStatus *status);
int pipe_server_read_command(HANDLE hPipe, char *cmd_buf, int buf_size);
void pipe_server_record_log(const char *line);
void pipe_server_clear_replay(void);
void pipe_server_close(HANDLE hPipe);

#endif
