#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <stdio.h>
#include <string.h>
#include "watchdog.h"
#include "logger.h"
#include "health.h"

static Watchdog *g_watchdog_instance;

static const char *exit_code_name(DWORD code) {
    switch (code) {
        case 0: return "CLEAN_EXIT";
        case 1: return "APP_CRASH";
        case 0xC0000005u: return "ACCESS_VIOLATION";
        case 0xC00000FDu: return "STACK_OVERFLOW";
        default: return "UNKNOWN";
    }
}

static void log_child_exit(Watchdog *wd, DWORD exit_code) {
    wd->status.child_mttr_ms = wd->child_started_at
        ? GetTickCount64() - wd->child_started_at : 0;
    wd->status.peak_job_memory_bytes = wd->child.peak_job_memory_bytes;
    logger_log(exit_code ? LOG_WARN : LOG_INFO,
               "Child PID %lu exited 0x%08lX (%s), MTTR %llu ms, peak job memory %llu bytes",
               (unsigned long)wd->child.pid, (unsigned long)exit_code,
               exit_code_name(exit_code),
               (unsigned long long)wd->status.child_mttr_ms,
               (unsigned long long)wd->status.peak_job_memory_bytes);
}

static BOOL WINAPI console_ctrl_handler(DWORD ctrl_type) {
    if (ctrl_type != CTRL_C_EVENT && ctrl_type != CTRL_BREAK_EVENT &&
        ctrl_type != CTRL_CLOSE_EVENT && ctrl_type != CTRL_LOGOFF_EVENT &&
        ctrl_type != CTRL_SHUTDOWN_EVENT) return FALSE;
    if (g_watchdog_instance) g_watchdog_instance->running = 0;
    return TRUE;
}

static void record_crash_time(Watchdog *wd) {
    wd->last_crash_times[wd->crash_time_index++ % 100] = GetTickCount64();
}

static int check_crash_rate(const Watchdog *wd) {
    ULONGLONG now = GetTickCount64();
    ULONGLONG window_ms = (ULONGLONG)wd->config.crash_window_seconds * 1000ULL;
    int total = wd->crash_time_index < 100 ? wd->crash_time_index : 100;
    int count = 0, i;
    for (i = 0; i < total; i++)
        if (now - wd->last_crash_times[i] <= window_ms) count++;
    return count > wd->config.max_crashes_in_window;
}

static void update_log_tail(Watchdog *wd) {
    FILE *file;
    long size, offset;
    size_t read_count;
    file = fopen(wd->config.log_file, "rb");
    if (!file) {
        wd->status.log_tail[0] = '\0';
        return;
    }
    if (fseek(file, 0, SEEK_END) != 0 || (size = ftell(file)) < 0) {
        fclose(file);
        wd->status.log_tail[0] = '\0';
        return;
    }
    offset = size > (long)sizeof(wd->status.log_tail) - 1
           ? size - (long)sizeof(wd->status.log_tail) + 1 : 0;
    if (fseek(file, offset, SEEK_SET) != 0) {
        fclose(file);
        wd->status.log_tail[0] = '\0';
        return;
    }
    read_count = fread(wd->status.log_tail, 1, sizeof(wd->status.log_tail) - 1, file);
    wd->status.log_tail[read_count] = '\0';
    fclose(file);
}

static void update_status(Watchdog *wd, DWORD exit_code) {
    SYSTEMTIME time;
    strncpy(wd->status.child_command, wd->config.command,
            sizeof(wd->status.child_command) - 1);
    wd->status.child_command[sizeof(wd->status.child_command) - 1] = '\0';
    wd->status.child_pid = wd->child.pid;
    wd->status.child_running = wd->child.running;
    wd->status.restart_count = wd->restart_count;
    wd->status.last_exit_code = exit_code;
    wd->status.breaker_state = wd->backoff.breaker_state;
    GetLocalTime(&time);
    _snprintf(wd->status.last_restart_time, sizeof(wd->status.last_restart_time),
              "%04d-%02d-%02d %02d:%02d:%02d",
              (int)time.wYear, (int)time.wMonth, (int)time.wDay,
              (int)time.wHour, (int)time.wMinute, (int)time.wSecond);
    update_log_tail(wd);
}

static void cancel_pipe_io(HANDLE pipe, OVERLAPPED *operation) {
    DWORD transferred;
    CancelIoEx(pipe, operation);
    GetOverlappedResult(pipe, operation, &transferred, TRUE);
}

static void handle_pipe_command(Watchdog *wd) {
    OVERLAPPED operation;
    BOOL connected;
    DWORD error;
    char command[256];
    if (wd->hPipe == INVALID_HANDLE_VALUE) return;
    memset(&operation, 0, sizeof(operation));
    operation.hEvent = CreateEventA(NULL, TRUE, FALSE, NULL);
    if (!operation.hEvent) return;
    connected = ConnectNamedPipe(wd->hPipe, &operation);
    if (!connected) {
        error = GetLastError();
        if (error == ERROR_IO_PENDING) {
            DWORD wait = WaitForSingleObject(operation.hEvent, 50);
            if (wait != WAIT_OBJECT_0) {
                cancel_pipe_io(wd->hPipe, &operation);
                CloseHandle(operation.hEvent);
                return;
            }
            {
                DWORD transferred;
                if (!GetOverlappedResult(wd->hPipe, &operation, &transferred, FALSE)) {
                    CloseHandle(operation.hEvent);
                    return;
                }
            }
        } else if (error != ERROR_PIPE_CONNECTED) {
            CloseHandle(operation.hEvent);
            return;
        }
    }
    CloseHandle(operation.hEvent);
    if (pipe_server_read_command(wd->hPipe, command, sizeof(command)) > 0) {
        if (strcmp(command, "STOP") == 0) {
            logger_log(LOG_INFO, "Received STOP command via pipe");
            wd->running = 0;
        } else if (strcmp(command, "RESTART") == 0 && process_is_running(&wd->child) > 0) {
            logger_log(LOG_INFO, "Received RESTART command via pipe");
            if (process_terminate(&wd->child) == 0) wd->restart_requested = 1;
            else logger_log(LOG_ERROR, "Failed to stop child for restart");
        } else if (strcmp(command, "KILL_CHILD") == 0 &&
                   process_is_running(&wd->child) > 0) {
            logger_log(LOG_WARN, "Received KILL_CHILD command for PID %lu",
                       (unsigned long)wd->child.pid);
            if (TerminateProcess(wd->child.hProcess, 1) &&
                process_wait(&wd->child, 1000, NULL) == 0) {
                log_child_exit(wd, 1);
                wd->status.last_exit_code = 1;
                wd->restart_requested = 1;
            } else {
                logger_log(LOG_ERROR, "Failed to force-terminate child process");
            }
        } else if (strcmp(command, "CLEAR_LOGS") == 0) {
            if (logger_clear() == 0) {
                wd->status.log_tail[0] = '\0';
            } else {
                logger_log(LOG_ERROR, "Unable to clear log file");
            }
        } else if (strcmp(command, "STATUS") == 0) {
            update_log_tail(wd);
            wd->status.breaker_state = wd->backoff.breaker_state;
            if (pipe_server_send_status(wd->hPipe, &wd->status) != 0)
                logger_log(LOG_WARN, "Unable to send status through named pipe");
        }
    }
    DisconnectNamedPipe(wd->hPipe);
}

static void flush_final_status(Watchdog *wd) {
    int i;
    for (i = 0; i < 5; i++) handle_pipe_command(wd);
}

static void wait_before_restart(Watchdog *wd, int delay_ms) {
    int waited = 0;
    while (wd->running && waited < delay_ms) {
        int slice = delay_ms - waited;
        if (slice > 100) slice = 100;
        handle_pipe_command(wd);
        Sleep((DWORD)slice);
        waited += slice;
    }
}

static void apply_resource_metrics(Watchdog *wd) {
    ResourceMetrics metrics;
    unsigned int previous_flags = wd->status.anomaly_flags;
    if (resource_monitor_collect(wd->child.hProcess, &wd->monitor,
                                wd->config.max_cpu_percent,
                                wd->config.max_memory_mb, &metrics) != 0) {
        logger_log(LOG_WARN, "Unable to collect child resource metrics");
        return;
    }
    wd->status.cpu_percent = metrics.cpu_percent;
    wd->status.memory_mb = metrics.memory_mb;
    wd->status.cpu_ewma = metrics.cpu_ewma;
    wd->status.cpu_zscore = metrics.cpu_zscore;
    wd->status.memory_growth_mb_per_min = metrics.memory_growth_mb_per_min;
    wd->status.anomaly_flags = metrics.anomaly_flags;
    wd->status.breaker_state = wd->backoff.breaker_state;
    if (metrics.anomaly_flags && metrics.anomaly_flags != previous_flags) {
        logger_log(LOG_WARN, "Resource anomaly flags 0x%02X (CPU %.1f%%, RAM %.1f MB, Z %.2f, RAM slope %.2f MB/min)",
                   metrics.anomaly_flags, metrics.cpu_percent, metrics.memory_mb,
                   metrics.cpu_zscore, metrics.memory_growth_mb_per_min);
    }
}

int watchdog_init_config(Watchdog *wd, const WatchdogConfig *cfg) {
    if (!wd) return -1;
    memset(wd, 0, sizeof(*wd));
    wd->hPipe = INVALID_HANDLE_VALUE;
    if (cfg) wd->config = *cfg;
    else config_set_defaults(&wd->config);
    if (logger_init(wd->config.log_file) != 0) {
        fprintf(stderr, "Failed to initialize logger: %s\n", wd->config.log_file);
        return -1;
    }
    backoff_init(&wd->backoff, wd->config.restart_delay_ms,
                 wd->config.max_restart_delay_ms);
    resource_monitor_init(&wd->monitor);
    wd->hPipe = pipe_server_create();
    if (wd->hPipe == INVALID_HANDLE_VALUE)
        logger_log(LOG_WARN, "Failed to create named pipe server");
    wd->running = 1;
    g_watchdog_instance = wd;
    if (!SetConsoleCtrlHandler(console_ctrl_handler, TRUE))
        logger_log(LOG_WARN, "Unable to register console shutdown handler");
    logger_log(LOG_INFO, "Watchdog initialized for command: %s %s",
               wd->config.command, wd->config.args);
    return 0;
}

int watchdog_init(Watchdog *wd, const char *config_path) {
    WatchdogConfig config;
    if (!config_path) return watchdog_init_config(wd, NULL);
    if (config_load(config_path, &config) != 0) {
        fprintf(stderr, "Failed to load config: %s\n", config_path);
        return -1;
    }
    return watchdog_init_config(wd, &config);
}

int watchdog_run(Watchdog *wd) {
    DWORD health_timer = 0;
    if (!wd || !wd->config.command[0]) {
        logger_log(LOG_ERROR, "No command specified");
        return -1;
    }
    while (wd->running) {
        DWORD exit_code = 0;
        ULONGLONG started_at;
        int stable_reset = 0;
        if (!backoff_breaker_allow(&wd->backoff, GetTickCount64())) {
            wd->status.breaker_state = wd->backoff.breaker_state;
            handle_pipe_command(wd);
            Sleep(100);
            continue;
        }
        logger_log(LOG_INFO, "Starting child process (attempt %d/%d): %s",
                   wd->restart_count + 1, wd->config.max_restarts, wd->config.command);
        if (process_start(&wd->child, wd->config.command, wd->config.args,
                          wd->config.job_memory_limit_enabled,
                          wd->config.max_memory_mb,
                          wd->config.max_active_processes) != 0) {
            logger_log(LOG_ERROR, "Failed to start process: %s", wd->config.command);
            backoff_breaker_failure(&wd->backoff, GetTickCount64());
            wd->restart_count++;
            update_status(wd, (DWORD)-1);
            if (wd->restart_count >= wd->config.max_restarts) {
                logger_log(LOG_ERROR, "Maximum restart attempts (%d) exceeded",
                           wd->config.max_restarts);
                flush_final_status(wd);
                return -1;
            }
            wait_before_restart(wd, backoff_next_delay(&wd->backoff));
            continue;
        }
        logger_log(LOG_INFO, "Child process started with PID %lu",
                   (unsigned long)wd->child.pid);
        wd->child_started_at = GetTickCount64();
        update_status(wd, 0);
        resource_monitor_init(&wd->monitor);
        started_at = GetTickCount64();
        health_timer = 0;
        while (wd->running) {
            if (wd->restart_requested) {
                wd->restart_requested = 0;
                backoff_breaker_failure(&wd->backoff, GetTickCount64());
                wd->restart_count++;
                update_status(wd, wd->status.last_exit_code);
                if (wd->restart_count >= wd->config.max_restarts) {
                    wd->running = 0;
                    flush_final_status(wd);
                    return -1;
                }
                wait_before_restart(wd, backoff_next_delay(&wd->backoff));
                break;
            }
            int wait_result = process_wait(&wd->child, 1000, &exit_code);
            if (wait_result == 0) {
                log_child_exit(wd, exit_code);
                update_status(wd, exit_code);
                wd->status.child_mttr_ms = GetTickCount64() - wd->child_started_at;
                wd->status.peak_job_memory_bytes = wd->child.peak_job_memory_bytes;
                if (exit_code == 0 && !wd->config.restart_on_clean_exit) {
                    logger_log(LOG_INFO, "Child exited normally, not restarting");
                    wd->running = 0;
                    flush_final_status(wd);
                    return 0;
                }
                if (exit_code != 0) {
                    record_crash_time(wd);
                    if (check_crash_rate(wd)) {
                        logger_log(LOG_ERROR, "Crash rate exceeded: %d crashes within %d seconds",
                                   wd->config.max_crashes_in_window,
                                   wd->config.crash_window_seconds);
                        wd->running = 0;
                        flush_final_status(wd);
                        return -1;
                    }
                }
                backoff_breaker_failure(&wd->backoff, GetTickCount64());
                wd->restart_count++;
                wd->status.restart_count = wd->restart_count;
                if (exit_code == 0)
                    logger_log(LOG_INFO, "Restarting child after clean exit (restart %d)",
                               wd->restart_count);
                if (wd->restart_count >= wd->config.max_restarts) {
                    logger_log(LOG_ERROR, "Maximum restart attempts (%d) exceeded",
                               wd->config.max_restarts);
                    wd->running = 0;
                    flush_final_status(wd);
                    return -1;
                }
                wait_before_restart(wd, backoff_next_delay(&wd->backoff));
                break;
            }
            if (wait_result < 0) {
                logger_log(LOG_ERROR, "Error waiting for child process");
                if (wd->child.hProcess) process_terminate(&wd->child);
                break;
            }
            if (!stable_reset && GetTickCount64() - started_at >= 30000) {
                backoff_breaker_success(&wd->backoff);
                wd->status.breaker_state = CIRCUIT_CLOSED;
                stable_reset = 1;
            }
            if (wd->config.health_check_enabled) {
                health_timer += 1000;
                if (health_timer >= (DWORD)wd->config.health_check_interval_ms) {
                    health_timer = 0;
                    if (!health_check_tcp("127.0.0.1",
                                          wd->config.health_check_port, 2000))
                        logger_log(LOG_WARN, "Health check failed on port %d",
                                   wd->config.health_check_port);
                }
            }
            if (wd->config.resource_monitor_enabled)
                apply_resource_metrics(wd);
            handle_pipe_command(wd);
        }
        if (!wd->running) break;
        if (wd->child.hProcess) process_terminate(&wd->child);
    }
    return 0;
}

void watchdog_stop(Watchdog *wd) {
    if (!wd) return;
    wd->running = 0;
    if (wd->child.hProcess) {
        logger_log(LOG_INFO, "Stopping child process (PID %lu)",
                   (unsigned long)wd->child.pid);
        if (process_terminate(&wd->child) != 0)
            logger_log(LOG_ERROR, "Failed to stop child process");
        else {
            wd->status.peak_job_memory_bytes = wd->child.peak_job_memory_bytes;
            logger_log(LOG_INFO, "Peak child job memory %llu bytes",
                       (unsigned long long)wd->status.peak_job_memory_bytes);
        }
    }
}

void watchdog_cleanup(Watchdog *wd) {
    if (!wd) return;
    wd->running = 0;
    if (wd->child.hProcess && process_terminate(&wd->child) == 0) {
        wd->status.peak_job_memory_bytes = wd->child.peak_job_memory_bytes;
        logger_log(LOG_INFO, "Peak child job memory %llu bytes",
                   (unsigned long long)wd->status.peak_job_memory_bytes);
    }
    if (wd->hPipe != INVALID_HANDLE_VALUE) {
        pipe_server_close(wd->hPipe);
        wd->hPipe = INVALID_HANDLE_VALUE;
    }
    logger_log(LOG_INFO, "Watchdog shutting down");
    logger_close();
    SetConsoleCtrlHandler(console_ctrl_handler, FALSE);
    g_watchdog_instance = NULL;
}
