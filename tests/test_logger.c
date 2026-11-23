#define _CRT_SECURE_NO_WARNINGS
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <stdio.h>
#include <string.h>
#include "../src/logger.h"

#define ASSERT(cond, p, f) do { if (cond) { printf("  PASS: %s\n", #cond); (*(p))++; } else { printf("  FAIL: %s (line %d)\n", #cond, __LINE__); (*(f))++; } } while(0)

void run_logger_tests(int *passes, int *failures) {
    printf("  [Test: logger_init and log]\n");
    {
        DeleteFileA("test_log_tmp.log");
        int result = logger_init("test_log_tmp.log");
        ASSERT(result == 0, passes, failures);

        logger_log(LOG_INFO, "Test info message %d", 42);
        logger_log(LOG_WARN, "Test warning message");
        logger_log(LOG_ERROR, "Test error message");

        logger_close();

        FILE *fp = fopen("test_log_tmp.log", "r");
        ASSERT(fp != NULL, passes, failures);

        if (fp) {
            char line[512];
            int found_info = 0;
            int found_warn = 0;
            int found_error = 0;

            while (fgets(line, sizeof(line), fp)) {
                if (strstr(line, "[INFO]") && strstr(line, "Test info message 42")) {
                    found_info = 1;
                }
                if (strstr(line, "[WARN]") && strstr(line, "Test warning message")) {
                    found_warn = 1;
                }
                if (strstr(line, "[ERROR]") && strstr(line, "Test error message")) {
                    found_error = 1;
                }
            }
            fclose(fp);

            ASSERT(found_info == 1, passes, failures);
            ASSERT(found_warn == 1, passes, failures);
            ASSERT(found_error == 1, passes, failures);
        }

        DeleteFileA("test_log_tmp.log");
    }

    printf("  [Test: logger_init with bad path]\n");
    {
        int result = logger_init("Z:\\nonexistent\\path\\log.txt");
        ASSERT(result == -1, passes, failures);
    }

    printf("  [Test: logger_log without init]\n");
    {
        logger_log(LOG_INFO, "This should not crash");
        (*passes)++;
        printf("  PASS: logger_log without init did not crash\n");
    }
}
