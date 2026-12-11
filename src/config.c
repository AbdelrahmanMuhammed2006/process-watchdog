#include <ctype.h>
#include <errno.h>
#include <limits.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "config.h"

static char *trim(char *text) {
    char *end;
    while (isspace((unsigned char)*text)) text++;
    end = text + strlen(text);
    while (end > text && isspace((unsigned char)end[-1])) end--;
    *end = '\0';
    return text;
}

static void copy_value(char *destination, size_t capacity, const char *value) {
    size_t length = strlen(value);
    if (length >= capacity) length = capacity - 1;
    memcpy(destination, value, length);
    destination[length] = '\0';
}

static int parse_int(const char *text, int minimum, int maximum, int *value) {
    char *end;
    long parsed;
    errno = 0;
    parsed = strtol(text, &end, 10);
    if (errno || end == text || *trim(end) || parsed < INT_MIN || parsed > INT_MAX) return 0;
    if (parsed < minimum) parsed = minimum;
    if (parsed > maximum) parsed = maximum;
    *value = (int)parsed;
    return 1;
}

void config_set_defaults(WatchdogConfig *cfg) {
    if (!cfg) return;
    memset(cfg, 0, sizeof(*cfg));
    copy_value(cfg->log_file, sizeof(cfg->log_file), "watchdog.log");
    cfg->max_restarts = 10;
    cfg->restart_delay_ms = 1000;
    cfg->max_restart_delay_ms = 30000;
    cfg->health_check_port = 8080;
    cfg->health_check_interval_ms = 5000;
    cfg->max_cpu_percent = 90;
    cfg->max_memory_mb = 512;
    cfg->crash_window_seconds = 60;
    cfg->max_crashes_in_window = 5;
    cfg->max_active_processes = 0;
}

int config_load(const char *filepath, WatchdogConfig *cfg) {
    FILE *file;
    char line[1024];
    if (!cfg) return -1;
    config_set_defaults(cfg);
    if (!filepath || !(file = fopen(filepath, "r"))) return -1;
    while (fgets(line, sizeof(line), file)) {
        char *entry, *equals, *key, *value;
        if (!strchr(line, '\n') && !feof(file)) {
            int ch;
            while ((ch = fgetc(file)) != '\n' && ch != EOF) {}
            continue;
        }
        entry = trim(line);
        if (!*entry || *entry == '#') continue;
        equals = strchr(entry, '=');
        if (!equals) continue;
        *equals = '\0';
        key = trim(entry);
        value = trim(equals + 1);
        if (strcmp(key, "command") == 0) {
            copy_value(cfg->command, sizeof(cfg->command), value);
        } else if (strcmp(key, "args") == 0) {
            copy_value(cfg->args, sizeof(cfg->args), value);
        } else if (strcmp(key, "log_file") == 0) {
            copy_value(cfg->log_file, sizeof(cfg->log_file), value);
        } else {
            int parsed;
#define SET_INT(name, field, low, high) \
            if (strcmp(key, name) == 0) { \
                if (parse_int(value, low, high, &parsed)) cfg->field = parsed; \
            } else
            SET_INT("max_restarts", max_restarts, 1, 100000)
            SET_INT("restart_delay_ms", restart_delay_ms, 1, 3600000)
            SET_INT("max_restart_delay_ms", max_restart_delay_ms, 1, 3600000)
            SET_INT("health_check_enabled", health_check_enabled, 0, 1)
            SET_INT("health_check_port", health_check_port, 1, 65535)
            SET_INT("health_check_interval_ms", health_check_interval_ms, 250, 600000)
            SET_INT("resource_monitor_enabled", resource_monitor_enabled, 0, 1)
            SET_INT("max_cpu_percent", max_cpu_percent, 1, 100)
            SET_INT("max_memory_mb", max_memory_mb, 1, 1048576)
            SET_INT("crash_window_seconds", crash_window_seconds, 1, 86400)
            SET_INT("max_crashes_in_window", max_crashes_in_window, 1, 100)
            SET_INT("restart_on_clean_exit", restart_on_clean_exit, 0, 1)
            SET_INT("restart_on_normal_exit", restart_on_clean_exit, 0, 1)
            SET_INT("job_memory_limit_enabled", job_memory_limit_enabled, 0, 1)
            SET_INT("max_active_processes", max_active_processes, 0, 4096)
            { }
#undef SET_INT
        }
    }
    if (ferror(file)) {
        fclose(file);
        return -1;
    }
    if (fclose(file) != 0) return -1;
    if (cfg->max_restart_delay_ms < cfg->restart_delay_ms)
        cfg->max_restart_delay_ms = cfg->restart_delay_ms;
    return 0;
}
