#define _CRT_SECURE_NO_WARNINGS
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "watchdog.h"

static void print_usage(const char *prog) {
    fprintf(stderr, "Usage:\n");
    fprintf(stderr, "  %s <config_file>\n", prog);
    fprintf(stderr, "  %s --command \"program.exe\" [--max-restarts N] [--delay MS]\n"
                    "      [--restart-on-clean-exit] [--resource-monitor]\n"
                    "      [--job-memory-limit] [--max-processes N]\n", prog);
}

int main(int argc, char *argv[]) {
    if (argc < 2) {
        print_usage(argv[0]);
        return 1;
    }

    Watchdog wd;
    char *config_path = NULL;
    int use_args = 0;
    WatchdogConfig cli_config;
    config_set_defaults(&cli_config);

    if (strcmp(argv[1], "--command") == 0) {
        use_args = 1;
        if (argc < 3) {
            fprintf(stderr, "Error: --command requires an argument\n");
            print_usage(argv[0]);
            return 1;
        }
        strncpy(cli_config.command, argv[2], sizeof(cli_config.command) - 1);

        int i;
        for (i = 3; i < argc; i++) {
            if (strcmp(argv[i], "--max-restarts") == 0 && i + 1 < argc) {
                cli_config.max_restarts = atoi(argv[++i]);
            } else if (strcmp(argv[i], "--delay") == 0 && i + 1 < argc) {
                cli_config.restart_delay_ms = atoi(argv[++i]);
            } else if (strcmp(argv[i], "--args") == 0 && i + 1 < argc) {
                strncpy(cli_config.args, argv[++i], sizeof(cli_config.args) - 1);
            } else if (strcmp(argv[i], "--restart-on-clean-exit") == 0) {
                cli_config.restart_on_clean_exit = 1;
            } else if (strcmp(argv[i], "--resource-monitor") == 0) {
                cli_config.resource_monitor_enabled = 1;
            } else if (strcmp(argv[i], "--job-memory-limit") == 0) {
                cli_config.job_memory_limit_enabled = 1;
            } else if (strcmp(argv[i], "--max-processes") == 0 && i + 1 < argc) {
                cli_config.max_active_processes = atoi(argv[++i]);
            } else {
                fprintf(stderr, "Unknown option: %s\n", argv[i]);
                print_usage(argv[0]);
                return 1;
            }
        }
    } else if (argv[1][0] == '-') {
        fprintf(stderr, "Unknown option: %s\n", argv[1]);
        print_usage(argv[0]);
        return 1;
    } else {
        config_path = argv[1];
    }

    int result;

    if (use_args) {
        if (watchdog_init_config(&wd, &cli_config) != 0) {
            return 1;
        }
    } else {
        if (watchdog_init(&wd, config_path) != 0) {
            return 1;
        }
    }

    result = watchdog_run(&wd);
    watchdog_cleanup(&wd);

    return (result == 0) ? 0 : 1;
}
