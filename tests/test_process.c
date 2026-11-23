#define _CRT_SECURE_NO_WARNINGS
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <stdio.h>
#include "../src/process.h"

#define ASSERT(cond, p, f) do { if (cond) { printf("  PASS: %s\n", #cond); (*(p))++; } else { printf("  FAIL: %s (line %d)\n", #cond, __LINE__); (*(f))++; } } while(0)

void run_process_tests(int *passes, int *failures) {
    ManagedProcess proc;

    printf("  [Test: start and wait for normal_program]\n");
    {
        int result = process_start(&proc, "normal_program.exe", "1");
        ASSERT(result == 0, passes, failures);
        ASSERT(proc.pid > 0, passes, failures);

        DWORD exit_code = 999;
        int wait = process_wait(&proc, 10000, &exit_code);
        ASSERT(wait == 0, passes, failures);
        ASSERT(exit_code == 0, passes, failures);
    }

    printf("  [Test: start and wait for crash_program]\n");
    {
        int result = process_start(&proc, "crash_program.exe", "42");
        ASSERT(result == 0, passes, failures);

        DWORD exit_code = 0;
        int wait = process_wait(&proc, 10000, &exit_code);
        ASSERT(wait == 0, passes, failures);
        ASSERT(exit_code == 42, passes, failures);
    }

    printf("  [Test: start hang_program and terminate]\n");
    {
        int result = process_start(&proc, "hang_program.exe", "");
        ASSERT(result == 0, passes, failures);

        Sleep(500);
        ASSERT(process_is_running(&proc) == 1, passes, failures);

        int term = process_terminate(&proc);
        ASSERT(term == 0, passes, failures);
        ASSERT(proc.running == 0, passes, failures);
    }

    printf("  [Test: start nonexistent program]\n");
    {
        int result = process_start(&proc, "nonexistent_program_xyz.exe", "");
        ASSERT(result == -1, passes, failures);
    }

    printf("  [Test: process_wait with timeout]\n");
    {
        int result = process_start(&proc, "slow_program.exe", "5");
        ASSERT(result == 0, passes, failures);

        DWORD exit_code;
        int wait = process_wait(&proc, 500, &exit_code);
        ASSERT(wait == 1, passes, failures);

        process_terminate(&proc);
    }
}
