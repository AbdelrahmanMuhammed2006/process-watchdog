#ifndef RESOURCE_MONITOR_H
#define RESOURCE_MONITOR_H

#define WIN32_LEAN_AND_MEAN
#include <windows.h>

int resource_get_cpu_percent(HANDLE hProcess, double *cpu_percent);
int resource_get_memory_mb(HANDLE hProcess, double *memory_mb);

#endif
