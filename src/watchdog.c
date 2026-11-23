#define _CRT_SECURE_NO_WARNINGS
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <stdio.h>
#include <string.h>
#include "watchdog.h"
#include "logger.h"
#include "health.h"
#include "resource_monitor.h"

static Watchdog *g_watchdog_instance = NULL;

static BOOL WINAPI console_ctrl_handler(DWORD ctrl_type) {
    (void)ctrl_type;
    if (g_watchdog_instance) {
        g_watchdog_instance->running = 0;
    }
    return TRUE;
}

static ULONGLONG filetime_to_ms(FILETIME ft) {
    ULARGE_INTEGER ul;
    ul.LowPart = ft.dwLowDateTime;
    ul.HighPart = ft.dwHighDateTime;
    return ul.QuadPart / 10000ULL;
}

static void record_crash_time(Watchdog *wd) {
    FILETIME now;
    GetSystemTimeAsFileTime(&now);
    wd->last_crash_times[wd->crash_time_index % 100] = now;
    wd->crash_time_index++;
}

static int check_crash_rate(Watchdog *wd) {
    FILETIME now;
    GetSystemTimeAsFileTime(&now);
    ULONGLONG now_ms = filetime_to_ms(now);
    ULONGLONG window_ms = (ULONGLONG)wd->config.crash_window_seconds * 1000ULL;

    int count = 0;
    int total = (wd->crash_time_index < 100) ? wd->crash_time_index : 100;
    int i;

    for (i = 0; i < total; i++) {
        ULONGLONG crash_ms = filetime_to_ms(wd->last_crash_times[i]);
        if (now_ms - crash_ms <= window_ms) {
            count++;
        }
    }

    return (count >= wd->config.max_crashes_in_window) ? 1 : 0;
}

static void update_status(Watchdog *wd, DWORD exit_code) {
    strncpy(wd->status.child_command, wd->config.command, sizeof(wd->status.child_command) - 1);
    wd->status.child_command[sizeof(wd->status.child_command) - 1] = '\0';
    wd->status.child_pid = wd->child.pid;
    wd->status.child_running = wd->child.running;
    wd->status.restart_count = wd->restart_count;
    wd->status.last_exit_code = exit_code;

    SYSTEMTIME st;
    GetLocalTime(&st);
    _snprintf(wd->status.last_restart_time, sizeof(wd->status.last_restart_time),
              "%04d-%02d-%02d %02d:%02d:%02d",
              st.wYear, st.wMonth, st.wDay,
              st.wHour, st.wMinute, st.wSecond);

    FILE *fp = fopen(wd->config.log_file, "r");
    if (fp) {
        fseek(fp, 0, SEEK_END);
        long size = ftell(fp);
        long offset = (size > 1500) ? size - 1500 : 0;
        fseek(fp, offset, SEEK_SET);
        size_t n = fread(wd->status.log_tail, 1, sizeof(wd->status.log_tail) - 1, fp);
        wd->status.log_tail[n] = '\0';
        fclose(fp);
    } else {
        wd->status.log_tail[0] = '\0';
    }
}

static void handle_pipe_command(Watchdog *wd) {
    if (wd->hPipe == INVALID_HANDLE_VALUE) {
        return;
    }

    OVERLAPPED ol;
    memset(&ol, 0, sizeof(ol));
    ol.hEvent = CreateEvent(NULL, TRUE, FALSE, NULL);

    if (!ol.hEvent) {
        return;
    }

    BOOL connected = ConnectNamedPipe(wd->hPipe, &ol);

    if (!connected) {
        DWORD err = GetLastError();
        if (err == ERROR_IO_PENDING) {
            DWORD wait = WaitForSingleObject(ol.hEvent, 50);
            if (wait != WAIT_OBJECT_0) {
                CancelIo(wd->hPipe);
                CloseHandle(ol.hEvent);
                return;
            }
        } else if (err != ERROR_PIPE_CONNECTED) {
            CloseHandle(ol.hEvent);
            return;
        }
    }

    CloseHandle(ol.hEvent);

    char cmd[256];
    int result = pipe_server_read_command(wd->hPipe, cmd, sizeof(cmd));

    if (result > 0) {
        if (strcmp(cmd, "STOP") == 0) {
            logger_log(LOG_INFO, "Received STOP command via pipe");
            wd->running = 0;
        } else if (strcmp(cmd, "RESTART") == 0) {
            logger_log(LOG_INFO, "Received RESTART command via pipe");
            if (process_is_running(&wd->child)) {
                process_terminate(&wd->child);
            }
        } else if (strcmp(cmd, "STATUS") == 0) {
            pipe_server_send_status(wd->hPipe, &wd->status);
        }
    }

    DisconnectNamedPipe(wd->hPipe);
}

int watchdog_init_config(Watchdog *wd, const WatchdogConfig *cfg) {
    memset(wd, 0, sizeof(Watchdog));
    wd->hPipe = INVALID_HANDLE_VALUE;

    if (cfg) {
        wd->config = *cfg;
    } else {
        config_set_defaults(&wd->config);
    }

    if (logger_init(wd->config.log_file) != 0) {
        fprintf(stderr, "Failed to initialize logger: %s\n", wd->config.log_file);
        return -1;
    }

    backoff_init(&wd->backoff, wd->config.restart_delay_ms, wd->config.max_restart_delay_ms);

    wd->hPipe = pipe_server_create();
    if (wd->hPipe == INVALID_HANDLE_VALUE) {
        logger_log(LOG_WARN, "Failed to create named pipe server");
    }

    wd->running = 1;
    wd->restart_count = 0;
    wd->crash_time_index = 0;

    g_watchdog_instance = wd;
    SetConsoleCtrlHandler(console_ctrl_handler, TRUE);

    logger_log(LOG_INFO, "Watchdog initialized for command: %s %s", wd->config.command, wd->config.args);

    return 0;
}

int watchdog_init(Watchdog *wd, const char *config_path) {
    WatchdogConfig cfg;
    if (config_path) {
        if (config_load(config_path, &cfg) != 0) {
            fprintf(stderr, "Failed to load config: %s\n", config_path);
            return -1;
        }
        return watchdog_init_config(wd, &cfg);
    }
    return watchdog_init_config(wd, NULL);
}

int watchdog_run(Watchdog *wd) {
    if (wd->config.command[0] == '\0') {
        logger_log(LOG_ERROR, "No command specified");
        return -1;
    }

    DWORD health_check_timer = 0;

    while (wd->running) {
        logger_log(LOG_INFO, "Starting child process (attempt %d/%d): %s",
                   wd->restart_count + 1, wd->config.max_restarts, wd->config.command);

        if (process_start(&wd->child, wd->config.command, wd->config.args) != 0) {
            logger_log(LOG_ERROR, "Failed to start process: %s", wd->config.command);
            int delay = backoff_next_delay(&wd->backoff);
            logger_log(LOG_INFO, "Waiting %d ms before retry", delay);
            Sleep((DWORD)delay);
            wd->restart_count++;

            if (wd->restart_count >= wd->config.max_restarts) {
                logger_log(LOG_ERROR, "Maximum restart attempts (%d) exceeded", wd->config.max_restarts);
                return -1;
            }
            continue;
        }

        logger_log(LOG_INFO, "Child process started with PID %lu", (unsigned long)wd->child.pid);
        update_status(wd, 0);
        health_check_timer = 0;

        while (wd->running) {
            DWORD exit_code = 0;
            int wait_result = process_wait(&wd->child, 1000, &exit_code);

            if (wait_result == 0) {
                logger_log(LOG_INFO, "Child process (PID %lu) exited with code %lu",
                           (unsigned long)wd->child.pid, (unsigned long)exit_code);
                update_status(wd, exit_code);

                if (exit_code == 0 && !wd->config.restart_on_normal_exit) {
                    logger_log(LOG_INFO, "Child exited normally, not restarting");
                    wd->running = 0;
                    return 0;
                }

                record_crash_time(wd);

                if (check_crash_rate(wd)) {
                    logger_log(LOG_ERROR, "Crash rate exceeded: %d crashes within %d seconds",
                               wd->config.max_crashes_in_window, wd->config.crash_window_seconds);
                    wd->running = 0;
                    return -1;
                }

                wd->restart_count++;
                if (wd->restart_count >= wd->config.max_restarts) {
                    logger_log(LOG_ERROR, "Maximum restart attempts (%d) exceeded", wd->config.max_restarts);
                    wd->running = 0;
                    return -1;
                }

                int delay = backoff_next_delay(&wd->backoff);
                logger_log(LOG_INFO, "Restarting in %d ms (attempt %d/%d)",
                           delay, wd->restart_count + 1, wd->config.max_restarts);
                Sleep((DWORD)delay);
                break;
            }

            if (wait_result < 0) {
                logger_log(LOG_ERROR, "Error waiting for child process");
                break;
            }

            if (wd->config.health_check_enabled) {
                health_check_timer += 1000;
                if (health_check_timer >= (DWORD)wd->config.health_check_interval_ms) {
                    health_check_timer = 0;
                    int healthy = health_check_tcp("127.0.0.1", wd->config.health_check_port, 2000);
                    if (!healthy) {
                        logger_log(LOG_WARN, "Health check failed on port %d", wd->config.health_check_port);
                    }
                }
            }

            if (wd->config.resource_monitor_enabled && process_is_running(&wd->child)) {
                double cpu = 0.0, mem = 0.0;
                resource_get_cpu_percent(wd->child.hProcess, &cpu);
                resource_get_memory_mb(wd->child.hProcess, &mem);
                wd->status.cpu_percent = cpu;
                wd->status.memory_mb = mem;

                if (cpu > (double)wd->config.max_cpu_percent) {
                    logger_log(LOG_WARN, "CPU usage %.1f%% exceeds limit %d%%", cpu, wd->config.max_cpu_percent);
                }
                if (mem > (double)wd->config.max_memory_mb) {
                    logger_log(LOG_WARN, "Memory usage %.1f MB exceeds limit %d MB", mem, wd->config.max_memory_mb);
                }
            }

            handle_pipe_command(wd);
        }

        if (!wd->running) {
            break;
        }

        if (wd->child.running) {
            backoff_reset(&wd->backoff);
        }
    }

    return 0;
}

void watchdog_stop(Watchdog *wd) {
    wd->running = 0;
    if (process_is_running(&wd->child)) {
        logger_log(LOG_INFO, "Stopping child process (PID %lu)", (unsigned long)wd->child.pid);
        process_terminate(&wd->child);
    }
}

void watchdog_cleanup(Watchdog *wd) {
    if (process_is_running(&wd->child)) {
        process_terminate(&wd->child);
    }

    pipe_server_close(wd->hPipe);
    wd->hPipe = INVALID_HANDLE_VALUE;

    logger_log(LOG_INFO, "Watchdog shutting down");
    logger_close();

    SetConsoleCtrlHandler(console_ctrl_handler, FALSE);
    g_watchdog_instance = NULL;
}
