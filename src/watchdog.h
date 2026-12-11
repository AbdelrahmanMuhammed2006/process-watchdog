#ifndef WATCHDOG_H
#define WATCHDOG_H

#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include "config.h"
#include "process.h"
#include "backoff.h"
#include "pipe_server.h"
#include "resource_monitor.h"

typedef struct {
    WatchdogConfig config;
    ManagedProcess child;
    BackoffState backoff;
    ResourceMonitor monitor;
    WatchdogStatus status;
    HANDLE hPipe;
    int running;
    int restart_count;
    int restart_requested;
    ULONGLONG child_started_at;
    ULONGLONG last_crash_times[100];
    int crash_time_index;
} Watchdog;

int watchdog_init(Watchdog *wd, const char *config_path);
int watchdog_init_config(Watchdog *wd, const WatchdogConfig *cfg);
int watchdog_run(Watchdog *wd);
void watchdog_stop(Watchdog *wd);
void watchdog_cleanup(Watchdog *wd);

#endif
