#ifndef BACKOFF_H
#define BACKOFF_H

#define WIN32_LEAN_AND_MEAN
#include <windows.h>

typedef enum {
    CIRCUIT_CLOSED,
    CIRCUIT_OPEN,
    CIRCUIT_HALF_OPEN
} CircuitBreakerState;

typedef struct {
    int base_delay_ms;
    int max_delay_ms;
    int attempt;
    int previous_delay_ms;
    unsigned int random_state;
    unsigned int failure_count;
    unsigned int failure_threshold;
    CircuitBreakerState breaker_state;
    DWORD breaker_cooldown_ms;
    ULONGLONG breaker_opened_at_ms;
    int probe_in_flight;
} BackoffState;

void backoff_init(BackoffState *state, int base_ms, int max_ms);
int backoff_next_delay(BackoffState *state);
void backoff_reset(BackoffState *state);
int backoff_breaker_allow(BackoffState *state, ULONGLONG now_ms);
void backoff_breaker_failure(BackoffState *state, ULONGLONG now_ms);
void backoff_breaker_success(BackoffState *state);

#endif
