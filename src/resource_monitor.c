#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <psapi.h>
#include <math.h>
#include <string.h>
#include "resource_monitor.h"

#define MEMORY_SLOPE_THRESHOLD_MB_PER_MIN 1.0

static ULONGLONG filetime_to_ull(FILETIME value) {
    ULARGE_INTEGER result;
    result.LowPart = value.dwLowDateTime;
    result.HighPart = value.dwHighDateTime;
    return result.QuadPart;
}

void resource_monitor_init(ResourceMonitor *monitor) {
    if (monitor) memset(monitor, 0, sizeof(*monitor));
}

static void calculate_cpu_zscore(const ResourceMonitor *monitor, double value,
                                 ResourceMetrics *metrics) {
    double mean = 0.0, variance = 0.0;
    unsigned int i, count = monitor->cpu_count;
    if (count < 4) return;
    for (i = 0; i < count; i++) mean += monitor->cpu_samples[i];
    mean /= count;
    for (i = 0; i < count; i++) {
        double delta = monitor->cpu_samples[i] - mean;
        variance += delta * delta;
    }
    variance /= count;
    if (variance <= 1e-12) {
        metrics->cpu_zscore = value > mean ? 100.0 : 0.0;
    } else {
        double standard_deviation = variance > 0.0 ? variance : 0.0;
        metrics->cpu_zscore = (value - mean) / sqrt(standard_deviation);
    }
    if (metrics->cpu_zscore > 2.5) metrics->anomaly_flags |= RESOURCE_ANOMALY_CPU_ZSCORE;
}

static void calculate_memory_slope(ResourceMonitor *monitor, ResourceMetrics *metrics) {
    double sum_x = 0.0, sum_y = 0.0, covariance = 0.0, variance = 0.0;
    double first_memory = 0.0, previous_memory = 0.0;
    unsigned int i, count = monitor->memory_count;
    int monotonic = 1;
    if (count < 5) return;
    for (i = 0; i < count; i++) {
        unsigned int index = (monitor->memory_next + RESOURCE_MONITOR_WINDOW - count + i) %
                             RESOURCE_MONITOR_WINDOW;
        double time = (double)(monitor->memory_times[index] - monitor->memory_times[
            (monitor->memory_next + RESOURCE_MONITOR_WINDOW - count) % RESOURCE_MONITOR_WINDOW]) / 60000.0;
        double memory = monitor->memory_samples[index];
        if (i == 0) {
            first_memory = memory;
            previous_memory = memory;
        } else if (memory < previous_memory) {
            monotonic = 0;
        }
        previous_memory = memory;
        sum_x += time;
        sum_y += memory;
    }
    if (!monotonic || previous_memory <= first_memory) return;
    {
        double mean_x = sum_x / count, mean_y = sum_y / count;
        for (i = 0; i < count; i++) {
            unsigned int index = (monitor->memory_next + RESOURCE_MONITOR_WINDOW - count + i) %
                                 RESOURCE_MONITOR_WINDOW;
            double time = (double)(monitor->memory_times[index] - monitor->memory_times[
                (monitor->memory_next + RESOURCE_MONITOR_WINDOW - count) % RESOURCE_MONITOR_WINDOW]) / 60000.0;
            double dx = time - mean_x;
            covariance += dx * (monitor->memory_samples[index] - mean_y);
            variance += dx * dx;
        }
    }
    if (variance > 0.0) metrics->memory_growth_mb_per_min = covariance / variance;
    if (metrics->memory_growth_mb_per_min >= MEMORY_SLOPE_THRESHOLD_MB_PER_MIN)
        metrics->anomaly_flags |= RESOURCE_ANOMALY_MEMORY_GROWTH;
}

void resource_monitor_observe(ResourceMonitor *monitor, double cpu_percent,
                              double memory_mb, ULONGLONG now_ms,
                              int max_cpu_percent, int max_memory_mb,
                              ResourceMetrics *metrics) {
    unsigned int index;
    if (!monitor || !metrics) return;
    memset(metrics, 0, sizeof(*metrics));
    metrics->cpu_percent = cpu_percent;
    metrics->memory_mb = memory_mb;
    if (monitor->cpu_count) {
        metrics->cpu_ewma = 0.3 * cpu_percent + 0.7 * monitor->cpu_ewma;
    } else {
        metrics->cpu_ewma = cpu_percent;
    }
    calculate_cpu_zscore(monitor, cpu_percent, metrics);
    if (cpu_percent > max_cpu_percent) metrics->anomaly_flags |= RESOURCE_ANOMALY_CPU_THRESHOLD;
    if (memory_mb > max_memory_mb) metrics->anomaly_flags |= RESOURCE_ANOMALY_MEMORY_THRESHOLD;
    index = monitor->memory_next;
    monitor->cpu_samples[index] = cpu_percent;
    monitor->memory_samples[index] = memory_mb;
    monitor->memory_times[index] = now_ms;
    monitor->memory_next = (index + 1) % RESOURCE_MONITOR_WINDOW;
    if (monitor->cpu_count < RESOURCE_MONITOR_WINDOW) monitor->cpu_count++;
    if (monitor->memory_count < RESOURCE_MONITOR_WINDOW) monitor->memory_count++;
    monitor->cpu_ewma = metrics->cpu_ewma;
    calculate_memory_slope(monitor, metrics);
}

int resource_monitor_collect(HANDLE process, ResourceMonitor *monitor,
                             int max_cpu_percent, int max_memory_mb,
                             ResourceMetrics *metrics) {
    FILETIME creation, exit_time, kernel, user;
    PROCESS_MEMORY_COUNTERS memory;
    ULONGLONG cpu_time, now, wall_delta;
    double cpu_percent = 0.0, memory_mb;
    if (!process || !monitor || !metrics ||
        !GetProcessTimes(process, &creation, &exit_time, &kernel, &user)) return -1;
    memset(&memory, 0, sizeof(memory));
    memory.cb = sizeof(memory);
    if (!GetProcessMemoryInfo(process, &memory, sizeof(memory))) return -1;
    now = GetTickCount64();
    cpu_time = filetime_to_ull(kernel) + filetime_to_ull(user);
    if (monitor->have_cpu_sample) {
        ULONGLONG previous = filetime_to_ull(monitor->previous_kernel) +
                             filetime_to_ull(monitor->previous_user);
        wall_delta = (now - monitor->previous_wall_ms) * 10000ULL;
        if (wall_delta && cpu_time >= previous)
            cpu_percent = (double)(cpu_time - previous) * 100.0 / (double)wall_delta;
    }
    monitor->previous_kernel = kernel;
    monitor->previous_user = user;
    monitor->previous_wall_ms = now;
    monitor->have_cpu_sample = 1;
    memory_mb = (double)memory.WorkingSetSize / (1024.0 * 1024.0);
    resource_monitor_observe(monitor, cpu_percent, memory_mb, now,
                             max_cpu_percent, max_memory_mb, metrics);
    return 0;
}
