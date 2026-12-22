#ifndef RADIO_SHUTDOWN_RUNNER_H
#define RADIO_SHUTDOWN_RUNNER_H
#include <stdbool.h>
#include <stdint.h>
#include "src/application/lifecycle/lifecycle.h"

typedef enum {
    SHUTDOWN_SERVICES, SHUTDOWN_AUDIO, SHUTDOWN_NETWORK,
    SHUTDOWN_CAMERA, SHUTDOWN_STORAGE, SHUTDOWN_DISPLAY,
    SHUTDOWN_PHASE_COUNT
} shutdown_phase_t;
typedef bool (*shutdown_phase_action_t)(void *,shutdown_phase_t);
typedef enum { SHUTDOWN_WAITING, SHUTDOWN_CONFIRMED,
               SHUTDOWN_FAILED, SHUTDOWN_UNCERTAIN } shutdown_result_t;
typedef shutdown_result_t (*shutdown_phase_poll_t)(void *,shutdown_phase_t,bool first);
typedef struct {
    void *context;
    shutdown_phase_action_t action;
    shutdown_phase_poll_t poll;
    uint64_t (*clock_ms)(void *);
    bool ran;
    bool confirmed[SHUTDOWN_PHASE_COUNT];
    shutdown_result_t result[SHUTDOWN_PHASE_COUNT];
    life_operation_t operation[SHUTDOWN_PHASE_COUNT];
    uint32_t budget_ms[SHUTDOWN_PHASE_COUNT];
    uint64_t deadline_ms[SHUTDOWN_PHASE_COUNT];
    uint64_t started_at_ms[SHUTDOWN_PHASE_COUNT],finished_at_ms[SHUTDOWN_PHASE_COUNT];
    unsigned started_mask;
} shutdown_runner_t;

/* Continue cleanup after a fault so independent hardware can still reach a
 * safe state. A failed phase remains unconfirmed for the final gate. */
bool shutdown_runner_run(shutdown_runner_t *runner);
void shutdown_runner_begin(shutdown_runner_t *runner,uint64_t now_ms,
                           const uint32_t budget_ms[SHUTDOWN_PHASE_COUNT]);
bool shutdown_runner_poll(shutdown_runner_t *runner,uint64_t now_ms);
bool shutdown_runner_finished(const shutdown_runner_t *runner);
bool shutdown_runner_confirmed(const shutdown_runner_t *runner);
#endif
