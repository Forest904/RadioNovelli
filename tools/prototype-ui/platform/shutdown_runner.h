#ifndef RADIO_SHUTDOWN_RUNNER_H
#define RADIO_SHUTDOWN_RUNNER_H
#include <stdbool.h>

typedef enum {
    SHUTDOWN_SERVICES, SHUTDOWN_AUDIO, SHUTDOWN_NETWORK,
    SHUTDOWN_CAMERA, SHUTDOWN_STORAGE, SHUTDOWN_DISPLAY,
    SHUTDOWN_PHASE_COUNT
} shutdown_phase_t;
typedef bool (*shutdown_phase_action_t)(void *,shutdown_phase_t);
typedef struct {
    void *context;
    shutdown_phase_action_t action;
    bool ran;
    bool confirmed[SHUTDOWN_PHASE_COUNT];
} shutdown_runner_t;

/* Continue cleanup after a fault so independent hardware can still reach a
 * safe state. A failed phase remains unconfirmed for the final gate. */
bool shutdown_runner_run(shutdown_runner_t *runner);
#endif
