#include "test.h"
#include "../src/resource_monitor.h"

int test_resource_monitor(void) {
    ResourceMonitor monitor;
    ResourceMetrics metrics;
    unsigned int i;
    resource_monitor_init(&monitor);
    for (i = 0; i < 4; i++)
        resource_monitor_observe(&monitor, 10.0 + 2.0 * i, 10.0,
                                 (ULONGLONG)i * 1000, 90, 512, &metrics);
    resource_monitor_observe(&monitor, 30.0, 10.0, 4000, 90, 512, &metrics);
    TEST_ASSERT(metrics.cpu_zscore > 7.60 && metrics.cpu_zscore < 7.61);
    TEST_ASSERT(metrics.anomaly_flags & RESOURCE_ANOMALY_CPU_ZSCORE);
    resource_monitor_init(&monitor);
    for (i = 0; i < 5; i++)
        resource_monitor_observe(&monitor, 10.0, 10.0 + i,
                                 (ULONGLONG)i * 60000, 90, 512, &metrics);
    TEST_ASSERT(metrics.anomaly_flags & RESOURCE_ANOMALY_MEMORY_GROWTH);
    TEST_ASSERT(metrics.memory_growth_mb_per_min >= 1.0);
    resource_monitor_observe(&monitor, 100.0, 16.0, 300000, 90, 512, &metrics);
    TEST_ASSERT(metrics.anomaly_flags & RESOURCE_ANOMALY_CPU_ZSCORE);
    TEST_ASSERT(metrics.anomaly_flags & RESOURCE_ANOMALY_CPU_THRESHOLD);
    TEST_ASSERT(metrics.cpu_ewma > 36.9 && metrics.cpu_ewma < 37.1);
    resource_monitor_observe(&monitor, 91.0, 600.0, 360000, 90, 512, &metrics);
    TEST_ASSERT(metrics.anomaly_flags & RESOURCE_ANOMALY_CPU_THRESHOLD);
    TEST_ASSERT(metrics.anomaly_flags & RESOURCE_ANOMALY_MEMORY_THRESHOLD);
    return 0;
}
