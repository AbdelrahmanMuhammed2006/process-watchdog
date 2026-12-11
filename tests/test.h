#ifndef TEST_H
#define TEST_H

#include <stdio.h>

#define TEST_ASSERT(condition) do { \
    if (!(condition)) { \
        fprintf(stderr, "%s:%d: assertion failed: %s\n", __FILE__, __LINE__, #condition); \
        return 1; \
    } \
} while (0)

int test_backoff(void);
int test_config(void);
int test_resource_monitor(void);
int test_integration(void);

#endif
