#define _CRT_SECURE_NO_WARNINGS
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <ctype.h>
#include "config.h"

static char *trim_whitespace(char *str) {
    while (isspace((unsigned char)*str)) {
        str++;
    }
    if (*str == '\0') {
        return str;
    }
    char *end = str + strlen(str) - 1;
    while (end > str && isspace((unsigned char)*end)) {
        end--;
    }
    *(end + 1) = '\0';
    return str;
}

void config_set_defaults(WatchdogConfig *cfg) {
    memset(cfg, 0, sizeof(WatchdogConfig));
    strncpy(cfg->log_file, "watchdog.log", sizeof(cfg->log_file) - 1);
    cfg->max_restarts = 10;
    cfg->restart_delay_ms = 1000;
    cfg->max_restart_delay_ms = 30000;
    cfg->health_check_enabled = 0;
    cfg->health_check_port = 8080;
    cfg->health_check_interval_ms = 5000;
    cfg->resource_monitor_enabled = 0;
    cfg->max_cpu_percent = 90;
    cfg->max_memory_mb = 512;
    cfg->crash_window_seconds = 60;
    cfg->max_crashes_in_window = 5;
    cfg->restart_on_normal_exit = 0;
}

int config_load(const char *filepath, WatchdogConfig *cfg) {
    config_set_defaults(cfg);

    FILE *fp = fopen(filepath, "r");
    if (!fp) {
        return -1;
    }

    char line[1024];
    while (fgets(line, sizeof(line), fp)) {
        char *trimmed = trim_whitespace(line);

        if (*trimmed == '\0' || *trimmed == '#') {
            continue;
        }

        char *eq = strchr(trimmed, '=');
        if (!eq) {
            continue;
        }

        *eq = '\0';
        char *key = trim_whitespace(trimmed);
        char *value = trim_whitespace(eq + 1);

        if (strcmp(key, "command") == 0) {
            strncpy(cfg->command, value, sizeof(cfg->command) - 1);
        } else if (strcmp(key, "args") == 0) {
            strncpy(cfg->args, value, sizeof(cfg->args) - 1);
        } else if (strcmp(key, "log_file") == 0) {
            strncpy(cfg->log_file, value, sizeof(cfg->log_file) - 1);
        } else if (strcmp(key, "max_restarts") == 0) {
            cfg->max_restarts = atoi(value);
        } else if (strcmp(key, "restart_delay_ms") == 0) {
            cfg->restart_delay_ms = atoi(value);
        } else if (strcmp(key, "max_restart_delay_ms") == 0) {
            cfg->max_restart_delay_ms = atoi(value);
        } else if (strcmp(key, "health_check_enabled") == 0) {
            cfg->health_check_enabled = atoi(value);
        } else if (strcmp(key, "health_check_port") == 0) {
            cfg->health_check_port = atoi(value);
        } else if (strcmp(key, "health_check_interval_ms") == 0) {
            cfg->health_check_interval_ms = atoi(value);
        } else if (strcmp(key, "resource_monitor_enabled") == 0) {
            cfg->resource_monitor_enabled = atoi(value);
        } else if (strcmp(key, "max_cpu_percent") == 0) {
            cfg->max_cpu_percent = atoi(value);
        } else if (strcmp(key, "max_memory_mb") == 0) {
            cfg->max_memory_mb = atoi(value);
        } else if (strcmp(key, "crash_window_seconds") == 0) {
            cfg->crash_window_seconds = atoi(value);
        } else if (strcmp(key, "max_crashes_in_window") == 0) {
            cfg->max_crashes_in_window = atoi(value);
        } else if (strcmp(key, "restart_on_normal_exit") == 0) {
            cfg->restart_on_normal_exit = atoi(value);
        }
    }

    fclose(fp);
    return 0;
}
