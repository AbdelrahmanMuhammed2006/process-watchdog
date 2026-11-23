#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <stdlib.h>
#include "backoff.h"

static int g_backoff_seeded = 0;

void backoff_init(BackoffState *state, int base_ms, int max_ms) {
    state->base_delay_ms = base_ms;
    state->max_delay_ms = max_ms;
    state->attempt = 0;

    if (!g_backoff_seeded) {
        srand((unsigned int)GetTickCount());
        g_backoff_seeded = 1;
    }
}

int backoff_next_delay(BackoffState *state) {
    int delay = state->base_delay_ms;
    int i;

    for (i = 0; i < state->attempt; i++) {
        delay *= 2;
        if (delay >= state->max_delay_ms) {
            delay = state->max_delay_ms;
            break;
        }
    }

    if (delay > state->max_delay_ms) {
        delay = state->max_delay_ms;
    }

    int jitter = 0;
    if (delay > 0) {
        jitter = rand() % (delay / 2 + 1);
    }

    state->attempt++;

    return delay + jitter;
}

void backoff_reset(BackoffState *state) {
    state->attempt = 0;
}
