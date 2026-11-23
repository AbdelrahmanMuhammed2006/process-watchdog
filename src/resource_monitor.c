#define _CRT_SECURE_NO_WARNINGS
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <psapi.h>
#include <stdio.h>
#include "resource_monitor.h"

#pragma comment(lib, "psapi.lib")

static ULONGLONG filetime_to_ull(FILETIME ft) {
    ULARGE_INTEGER ul;
    ul.LowPart = ft.dwLowDateTime;
    ul.HighPart = ft.dwHighDateTime;
    return ul.QuadPart;
}

static FILETIME g_prev_kernel = {0, 0};
static FILETIME g_prev_user = {0, 0};
static FILETIME g_prev_wall = {0, 0};
static int g_cpu_first_call = 1;

int resource_get_cpu_percent(HANDLE hProcess, double *cpu_percent) {
    if (!hProcess || !cpu_percent) {
        return -1;
    }

    FILETIME creation, exit_ft, kernel, user;
    if (!GetProcessTimes(hProcess, &creation, &exit_ft, &kernel, &user)) {
        return -1;
    }

    FILETIME now_ft;
    GetSystemTimeAsFileTime(&now_ft);

    if (g_cpu_first_call) {
        g_prev_kernel = kernel;
        g_prev_user = user;
        g_prev_wall = now_ft;
        g_cpu_first_call = 0;
        *cpu_percent = 0.0;
        return 0;
    }

    ULONGLONG kernel_delta = filetime_to_ull(kernel) - filetime_to_ull(g_prev_kernel);
    ULONGLONG user_delta = filetime_to_ull(user) - filetime_to_ull(g_prev_user);
    ULONGLONG wall_delta = filetime_to_ull(now_ft) - filetime_to_ull(g_prev_wall);

    if (wall_delta == 0) {
        *cpu_percent = 0.0;
    } else {
        *cpu_percent = ((double)(kernel_delta + user_delta) / (double)wall_delta) * 100.0;
    }

    g_prev_kernel = kernel;
    g_prev_user = user;
    g_prev_wall = now_ft;

    return 0;
}

int resource_get_memory_mb(HANDLE hProcess, double *memory_mb) {
    if (!hProcess || !memory_mb) {
        return -1;
    }

    PROCESS_MEMORY_COUNTERS pmc;
    memset(&pmc, 0, sizeof(pmc));
    pmc.cb = sizeof(pmc);

    if (!GetProcessMemoryInfo(hProcess, &pmc, sizeof(pmc))) {
        return -1;
    }

    *memory_mb = (double)pmc.WorkingSetSize / (1024.0 * 1024.0);

    return 0;
}
