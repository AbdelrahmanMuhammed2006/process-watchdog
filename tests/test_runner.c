#define _CRT_SECURE_NO_WARNINGS
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <stdio.h>
#include <string.h>

extern void run_config_tests(int *passes, int *failures);
extern void run_logger_tests(int *passes, int *failures);
extern void run_backoff_tests(int *passes, int *failures);
extern void run_process_tests(int *passes, int *failures);
extern void run_watchdog_tests(int *passes, int *failures);

int main(void) {
    int total_passes = 0;
    int total_failures = 0;

    printf("========================================\n");
    printf("  Process Restart Watchdog Test Suite\n");
    printf("========================================\n\n");

    printf(">>> Config Tests <<<\n");
    run_config_tests(&total_passes, &total_failures);

    printf("\n>>> Logger Tests <<<\n");
    run_logger_tests(&total_passes, &total_failures);

    printf("\n>>> Backoff Tests <<<\n");
    run_backoff_tests(&total_passes, &total_failures);

    printf("\n>>> Process Tests <<<\n");
    run_process_tests(&total_passes, &total_failures);

    printf("\n>>> Watchdog Integration Tests <<<\n");
    run_watchdog_tests(&total_passes, &total_failures);

    printf("\n========================================\n");
    printf("  Results: %d passed, %d failed\n", total_passes, total_failures);
    printf("========================================\n");

    return (total_failures > 0) ? 1 : 0;
}
