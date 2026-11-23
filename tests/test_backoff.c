#define _CRT_SECURE_NO_WARNINGS
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <stdio.h>
#include "../src/backoff.h"

#define ASSERT(cond, p, f) do { if (cond) { printf("  PASS: %s\n", #cond); (*(p))++; } else { printf("  FAIL: %s (line %d)\n", #cond, __LINE__); (*(f))++; } } while(0)

void run_backoff_tests(int *passes, int *failures) {
    BackoffState state;

    printf("  [Test: backoff_init]\n");
    backoff_init(&state, 1000, 30000);
    ASSERT(state.base_delay_ms == 1000, passes, failures);
    ASSERT(state.max_delay_ms == 30000, passes, failures);
    ASSERT(state.attempt == 0, passes, failures);

    printf("  [Test: first delay near base]\n");
    {
        int delay = backoff_next_delay(&state);
        ASSERT(delay >= 1000, passes, failures);
        ASSERT(delay <= 1500, passes, failures);
    }

    printf("  [Test: delays increase]\n");
    {
        int prev = 0;
        int increasing = 1;
        int i;
        backoff_reset(&state);

        for (i = 0; i < 5; i++) {
            int delay = backoff_next_delay(&state);
            if (i > 0 && delay < prev / 2) {
                increasing = 0;
            }
            prev = delay;
        }
        ASSERT(increasing == 1, passes, failures);
    }

    printf("  [Test: delay never exceeds max * 1.5]\n");
    {
        int within_bounds = 1;
        int i;
        backoff_reset(&state);

        for (i = 0; i < 20; i++) {
            int delay = backoff_next_delay(&state);
            if (delay > 45000) {
                within_bounds = 0;
            }
        }
        ASSERT(within_bounds == 1, passes, failures);
    }

    printf("  [Test: reset brings delay back to base range]\n");
    {
        backoff_reset(&state);
        ASSERT(state.attempt == 0, passes, failures);
        int delay = backoff_next_delay(&state);
        ASSERT(delay >= 1000, passes, failures);
        ASSERT(delay <= 1500, passes, failures);
    }
}
