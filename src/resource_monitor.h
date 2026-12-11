#ifndef RESOURCE_MONITOR_H
#define RESOURCE_MONITOR_H

#define WIN32_LEAN_AND_MEAN
#include <windows.h>

#define RESOURCE_MONITOR_WINDOW 8
#define RESOURCE_ANOMALY_CPU_THRESHOLD 0x01u
#define RESOURCE_ANOMALY_MEMORY_THRESHOLD 0x02u
#define RESOURCE_ANOMALY_CPU_ZSCORE 0x04u
#define RESOURCE_ANOMALY_MEMORY_GROWTH 0x08u

typedef struct {
    FILETIME previous_kernel;
    FILETIME previous_user;
    ULONGLONG previous_wall_ms;
    int have_cpu_sample;
    double cpu_ewma;
    double cpu_samples[RESOURCE_MONITOR_WINDOW];
    double memory_samples[RESOURCE_MONITOR_WINDOW];
    ULONGLONG memory_times[RESOURCE_MONITOR_WINDOW];
    unsigned int cpu_count;
    unsigned int memory_count;
    unsigned int memory_next;
} ResourceMonitor;

typedef struct {
    double cpu_percent;
    double memory_mb;
    double cpu_ewma;
    double cpu_zscore;
    double memory_growth_mb_per_min;
    unsigned int anomaly_flags;
} ResourceMetrics;

void resource_monitor_init(ResourceMonitor *monitor);
void resource_monitor_observe(ResourceMonitor *monitor, double cpu_percent,
                              double memory_mb, ULONGLONG now_ms,
                              int max_cpu_percent, int max_memory_mb,
                              ResourceMetrics *metrics);
int resource_monitor_collect(HANDLE process, ResourceMonitor *monitor,
                             int max_cpu_percent, int max_memory_mb,
                             ResourceMetrics *metrics);

#endif
