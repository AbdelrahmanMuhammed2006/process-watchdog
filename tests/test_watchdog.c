#define _CRT_SECURE_NO_WARNINGS
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <stdio.h>
#include <string.h>
#include "../src/config.h"
#include "../src/backoff.h"

#define ASSERT(cond, p, f) do { if (cond) { printf("  PASS: %s\n", #cond); (*(p))++; } else { printf("  FAIL: %s (line %d)\n", #cond, __LINE__); (*(f))++; } } while(0)

void run_watchdog_tests(int *passes, int *failures) {
    printf("  [Test: config loading for watchdog scenario]\n");
    {
        FILE *fp = fopen("test_wd_config.ini", "w");
        if (fp) {
            fprintf(fp, "command=crash_program.exe\n");
            fprintf(fp, "max_restarts=3\n");
            fprintf(fp, "restart_delay_ms=100\n");
            fprintf(fp, "max_restart_delay_ms=200\n");
            fprintf(fp, "crash_window_seconds=60\n");
            fprintf(fp, "max_crashes_in_window=10\n");
            fclose(fp);
        }

        WatchdogConfig cfg;
        int result = config_load("test_wd_config.ini", &cfg);
        ASSERT(result == 0, passes, failures);
        ASSERT(strcmp(cfg.command, "crash_program.exe") == 0, passes, failures);
        ASSERT(cfg.max_restarts == 3, passes, failures);
        ASSERT(cfg.restart_delay_ms == 100, passes, failures);
        DeleteFileA("test_wd_config.ini");
    }

    printf("  [Test: backoff with watchdog-like parameters]\n");
    {
        BackoffState bs;
        backoff_init(&bs, 100, 1000);

        int d1 = backoff_next_delay(&bs);
        int d2 = backoff_next_delay(&bs);
        int d3 = backoff_next_delay(&bs);

        ASSERT(d1 >= 100, passes, failures);
        ASSERT(d2 >= d1 / 2, passes, failures);
        ASSERT(d3 <= 1500, passes, failures);

        backoff_reset(&bs);
        int d4 = backoff_next_delay(&bs);
        ASSERT(d4 >= 100, passes, failures);
        ASSERT(d4 <= 150, passes, failures);
    }

    printf("  [Test: normal exit config]\n");
    {
        FILE *fp = fopen("test_wd_normal.ini", "w");
        if (fp) {
            fprintf(fp, "command=normal_program.exe\n");
            fprintf(fp, "args=1\n");
            fprintf(fp, "restart_on_normal_exit=0\n");
            fprintf(fp, "max_restarts=5\n");
            fclose(fp);
        }

        WatchdogConfig cfg;
        int result = config_load("test_wd_normal.ini", &cfg);
        ASSERT(result == 0, passes, failures);
        ASSERT(cfg.restart_on_normal_exit == 0, passes, failures);
        ASSERT(strcmp(cfg.command, "normal_program.exe") == 0, passes, failures);
        DeleteFileA("test_wd_normal.ini");
    }

    printf("  [Test: resource monitor config]\n");
    {
        FILE *fp = fopen("test_wd_res.ini", "w");
        if (fp) {
            fprintf(fp, "command=cpu_hog.exe\n");
            fprintf(fp, "resource_monitor_enabled=1\n");
            fprintf(fp, "max_cpu_percent=80\n");
            fprintf(fp, "max_memory_mb=256\n");
            fclose(fp);
        }

        WatchdogConfig cfg;
        int result = config_load("test_wd_res.ini", &cfg);
        ASSERT(result == 0, passes, failures);
        ASSERT(cfg.resource_monitor_enabled == 1, passes, failures);
        ASSERT(cfg.max_cpu_percent == 80, passes, failures);
        ASSERT(cfg.max_memory_mb == 256, passes, failures);
        DeleteFileA("test_wd_res.ini");
    }
}
