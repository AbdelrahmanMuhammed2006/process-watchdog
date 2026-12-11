#ifndef CONFIG_H
#define CONFIG_H

typedef struct {
    char command[512];
    char args[512];
    char log_file[256];
    int max_restarts;
    int restart_delay_ms;
    int max_restart_delay_ms;
    int health_check_enabled;
    int health_check_port;
    int health_check_interval_ms;
    int resource_monitor_enabled;
    int max_cpu_percent;
    int max_memory_mb;
    int crash_window_seconds;
    int max_crashes_in_window;
    int restart_on_clean_exit;
    int job_memory_limit_enabled;
    int max_active_processes;
} WatchdogConfig;

int config_load(const char *filepath, WatchdogConfig *cfg);
void config_set_defaults(WatchdogConfig *cfg);

#endif
