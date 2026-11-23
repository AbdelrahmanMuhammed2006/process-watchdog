#define _CRT_SECURE_NO_WARNINGS
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <stdio.h>
#include <string.h>
#include "../src/config.h"

#define ASSERT(cond, p, f) do { if (cond) { printf("  PASS: %s\n", #cond); (*(p))++; } else { printf("  FAIL: %s (line %d)\n", #cond, __LINE__); (*(f))++; } } while(0)

void run_config_tests(int *passes, int *failures) {
    WatchdogConfig cfg;

    printf("  [Test: config_set_defaults]\n");
    config_set_defaults(&cfg);
    ASSERT(cfg.max_restarts == 10, passes, failures);
    ASSERT(cfg.restart_delay_ms == 1000, passes, failures);
    ASSERT(cfg.max_restart_delay_ms == 30000, passes, failures);
    ASSERT(strcmp(cfg.log_file, "watchdog.log") == 0, passes, failures);
    ASSERT(cfg.crash_window_seconds == 60, passes, failures);
    ASSERT(cfg.max_crashes_in_window == 5, passes, failures);
    ASSERT(cfg.restart_on_normal_exit == 0, passes, failures);

    printf("  [Test: config_load with valid file]\n");
    {
        FILE *fp = fopen("test_config_tmp.ini", "w");
        if (fp) {
            fprintf(fp, "command=notepad.exe\n");
            fprintf(fp, "args=test.txt\n");
            fprintf(fp, "max_restarts=5\n");
            fprintf(fp, "restart_delay_ms=2000\n");
            fprintf(fp, "  health_check_enabled = 1  \n");
            fprintf(fp, "# This is a comment\n");
            fprintf(fp, "\n");
            fprintf(fp, "bad line without equals\n");
            fclose(fp);
        }
        int result = config_load("test_config_tmp.ini", &cfg);
        ASSERT(result == 0, passes, failures);
        ASSERT(strcmp(cfg.command, "notepad.exe") == 0, passes, failures);
        ASSERT(strcmp(cfg.args, "test.txt") == 0, passes, failures);
        ASSERT(cfg.max_restarts == 5, passes, failures);
        ASSERT(cfg.restart_delay_ms == 2000, passes, failures);
        ASSERT(cfg.health_check_enabled == 1, passes, failures);
        DeleteFileA("test_config_tmp.ini");
    }

    printf("  [Test: config_load with missing file]\n");
    {
        int result = config_load("nonexistent_file.ini", &cfg);
        ASSERT(result == -1, passes, failures);
    }

    printf("  [Test: config_load with empty file]\n");
    {
        FILE *fp = fopen("test_empty.ini", "w");
        if (fp) fclose(fp);
        config_set_defaults(&cfg);
        int result = config_load("test_empty.ini", &cfg);
        ASSERT(result == 0, passes, failures);
        ASSERT(cfg.max_restarts == 10, passes, failures);
        DeleteFileA("test_empty.ini");
    }
}
