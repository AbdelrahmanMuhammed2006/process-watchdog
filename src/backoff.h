#ifndef BACKOFF_H
#define BACKOFF_H

typedef struct {
    int base_delay_ms;
    int max_delay_ms;
    int attempt;
} BackoffState;

void backoff_init(BackoffState *state, int base_ms, int max_ms);
int backoff_next_delay(BackoffState *state);
void backoff_reset(BackoffState *state);

#endif
