#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <stdint.h>
#include "backoff.h"

static unsigned int next_random(BackoffState *state) {
    unsigned int value = state->random_state;
    value ^= value << 13;
    value ^= value >> 17;
    value ^= value << 5;
    state->random_state = value ? value : 0x9e3779b9u;
    return state->random_state;
}

void backoff_init(BackoffState *state, int base_ms, int max_ms) {
    if (!state) return;
    state->base_delay_ms = base_ms > 0 ? base_ms : 1;
    state->max_delay_ms = max_ms >= state->base_delay_ms ? max_ms : state->base_delay_ms;
    state->previous_delay_ms = state->base_delay_ms;
    state->attempt = 0;
    state->random_state = (unsigned int)GetTickCount() ^ (unsigned int)(uintptr_t)state;
    if (!state->random_state) state->random_state = 0x9e3779b9u;
    state->failure_count = 0;
    state->failure_threshold = 5;
    state->breaker_state = CIRCUIT_CLOSED;
    state->breaker_cooldown_ms = 5000;
    state->breaker_opened_at_ms = 0;
    state->probe_in_flight = 0;
}

int backoff_next_delay(BackoffState *state) {
    unsigned long long upper;
    unsigned int range;
    int delay;
    if (!state) return 0;
    upper = (unsigned long long)state->previous_delay_ms * 3u;
    if (upper > (unsigned int)state->max_delay_ms) upper = (unsigned int)state->max_delay_ms;
    if (upper < (unsigned int)state->base_delay_ms) upper = (unsigned int)state->base_delay_ms;
    range = (unsigned int)(upper - (unsigned int)state->base_delay_ms + 1u);
    delay = state->base_delay_ms + (int)(next_random(state) % range);
    state->previous_delay_ms = delay;
    state->attempt++;
    return delay;
}

void backoff_reset(BackoffState *state) {
    if (!state) return;
    state->attempt = 0;
    state->previous_delay_ms = state->base_delay_ms;
}

int backoff_breaker_allow(BackoffState *state, ULONGLONG now_ms) {
    if (!state) return 0;
    if (state->breaker_state == CIRCUIT_CLOSED) return 1;
    if (state->breaker_state == CIRCUIT_OPEN) {
        if (now_ms - state->breaker_opened_at_ms < state->breaker_cooldown_ms) return 0;
        state->breaker_state = CIRCUIT_HALF_OPEN;
        state->probe_in_flight = 0;
    }
    if (state->probe_in_flight) return 0;
    state->probe_in_flight = 1;
    return 1;
}

void backoff_breaker_failure(BackoffState *state, ULONGLONG now_ms) {
    if (!state) return;
    state->probe_in_flight = 0;
    if (state->breaker_state == CIRCUIT_HALF_OPEN) {
        state->breaker_state = CIRCUIT_OPEN;
        state->breaker_opened_at_ms = now_ms;
        return;
    }
    if (state->failure_count < state->failure_threshold) state->failure_count++;
    if (state->failure_count >= state->failure_threshold) {
        state->breaker_state = CIRCUIT_OPEN;
        state->breaker_opened_at_ms = now_ms;
    }
}

void backoff_breaker_success(BackoffState *state) {
    if (!state) return;
    state->failure_count = 0;
    state->breaker_state = CIRCUIT_CLOSED;
    state->probe_in_flight = 0;
    state->breaker_opened_at_ms = 0;
    backoff_reset(state);
}
