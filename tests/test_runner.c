#include "test.h"

int main(void) {
    int (*tests[])(void) = {
        test_backoff,
        test_config,
        test_resource_monitor,
        test_integration
    };
    const char *names[] = {
        "backoff",
        "config",
        "resource monitor",
        "integration"
    };
    unsigned int i;
    for (i = 0; i < sizeof(tests) / sizeof(tests[0]); i++) {
        if (tests[i]()) return 1;
        printf("PASS: %s\n", names[i]);
    }
    return 0;
}
