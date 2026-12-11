#include <windows.h>
#include <stdio.h>
#include <string.h>
#include "test.h"
#include "../src/config.h"

int test_config(void) {
    char directory[MAX_PATH], filepath[MAX_PATH], missing[MAX_PATH];
    FILE *file;
    WatchdogConfig config;
    DWORD length = GetTempPathA(MAX_PATH, directory);
    TEST_ASSERT(length > 0 && length < MAX_PATH);
    TEST_ASSERT(GetTempFileNameA(directory, "wdg", 0, filepath) != 0);
    file = fopen(filepath, "w");
    TEST_ASSERT(file != NULL);
    fputs("# defaults and parsing\n command =  C:\\Program Files\\worker.exe  \n"
          "args = --mode safe  \nmax_restarts = 7\nrestart_delay_ms = 900\n"
          "max_restart_delay_ms = 100\nmax_cpu_percent = 101\n"
          "health_check_enabled = malformed\nrestart_on_clean_exit = 1\n"
          "job_memory_limit_enabled = 1\nmax_active_processes = 4\nnot_a_setting\n", file);
    TEST_ASSERT(fclose(file) == 0);
    TEST_ASSERT(config_load(filepath, &config) == 0);
    TEST_ASSERT(strcmp(config.command, "C:\\Program Files\\worker.exe") == 0);
    TEST_ASSERT(strcmp(config.args, "--mode safe") == 0);
    TEST_ASSERT(config.max_restarts == 7);
    TEST_ASSERT(config.restart_delay_ms == 900);
    TEST_ASSERT(config.max_restart_delay_ms == 900);
    TEST_ASSERT(config.max_cpu_percent == 100);
    TEST_ASSERT(config.health_check_enabled == 0);
    TEST_ASSERT(config.restart_on_clean_exit == 1);
    TEST_ASSERT(config.job_memory_limit_enabled == 1);
    TEST_ASSERT(config.max_active_processes == 4);
    TEST_ASSERT(remove(filepath) == 0);
    TEST_ASSERT(GetTempFileNameA(directory, "wdg", 0, missing) != 0);
    TEST_ASSERT(DeleteFileA(missing));
    TEST_ASSERT(config_load(missing, &config) == -1);
    TEST_ASSERT(config.max_restarts == 10 && config.restart_delay_ms == 1000);
    TEST_ASSERT(config.restart_on_clean_exit == 0);
    TEST_ASSERT(config.job_memory_limit_enabled == 0);
    TEST_ASSERT(config.max_active_processes == 0);
    TEST_ASSERT(strcmp(config.log_file, "watchdog.log") == 0);
    return 0;
}
