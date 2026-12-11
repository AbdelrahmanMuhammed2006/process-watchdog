#include "test.h"
#include "../src/backoff.h"

int test_backoff(void) {
    BackoffState state;
    int previous = -1, varied = 0, i;
    backoff_init(&state, 10, 80);
    state.random_state = 0x12345678u;
    for (i = 0; i < 12; i++) {
        int delay = backoff_next_delay(&state);
        TEST_ASSERT(delay >= 10 && delay <= 80);
        if (previous >= 0 && delay != previous) varied = 1;
        previous = delay;
    }
    TEST_ASSERT(varied && state.attempt == 12);
    state.previous_delay_ms = 80;
    {
        int capped_delay = backoff_next_delay(&state);
        TEST_ASSERT(capped_delay >= 10 && capped_delay <= 80);
    }
    state.base_delay_ms = state.max_delay_ms = state.previous_delay_ms = 80;
    TEST_ASSERT(backoff_next_delay(&state) == 80);
    state.base_delay_ms = 10;
    backoff_reset(&state);
    TEST_ASSERT(state.attempt == 0 && state.previous_delay_ms == 10);
    state.failure_threshold = 2;
    backoff_breaker_failure(&state, 1000);
    TEST_ASSERT(state.breaker_state == CIRCUIT_CLOSED);
    backoff_breaker_failure(&state, 1100);
    TEST_ASSERT(state.breaker_state == CIRCUIT_OPEN);
    TEST_ASSERT(!backoff_breaker_allow(&state, 6099));
    TEST_ASSERT(backoff_breaker_allow(&state, 6100));
    TEST_ASSERT(state.breaker_state == CIRCUIT_HALF_OPEN);
    TEST_ASSERT(!backoff_breaker_allow(&state, 6101));
    backoff_breaker_failure(&state, 6102);
    TEST_ASSERT(state.breaker_state == CIRCUIT_OPEN);
    TEST_ASSERT(backoff_breaker_allow(&state, 11102));
    backoff_breaker_success(&state);
    TEST_ASSERT(state.breaker_state == CIRCUIT_CLOSED && state.failure_count == 0);
    return 0;
}
