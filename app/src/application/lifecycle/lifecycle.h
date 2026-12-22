#ifndef RADIO_APPLICATION_LIFECYCLE_H
#define RADIO_APPLICATION_LIFECYCLE_H
#include <stdbool.h>
#include "src/core/system/error.h"
#include <stdint.h>

/* A deadline bounds supervision, never a kernel call or hardware cleanup. */
typedef enum { LIFE_IDLE, LIFE_STARTING, LIFE_RUNNING, LIFE_STOPPING,
               LIFE_TERMINAL } life_phase_t;
typedef enum { LIFE_NONE, LIFE_SUCCESS, LIFE_FAILED_RELEASED,
               LIFE_RELEASE_UNCERTAIN, LIFE_COMMIT_UNCERTAIN,
               LIFE_RELEASE_AND_COMMIT_UNCERTAIN } life_outcome_t;
typedef struct {
    uint64_t id, generation, deadline_ms;
    life_phase_t phase;
    life_outcome_t outcome;
    int error;
    bool worker_reaped, release_confirmed, commit_required, commit_confirmed;
} life_operation_t;

bool life_start(life_operation_t *,uint64_t id,uint64_t generation,
                uint64_t now_ms,uint64_t budget_ms,bool commit_required);
bool life_running(life_operation_t *,uint64_t id,uint64_t generation);
bool life_stop(life_operation_t *,uint64_t id,uint64_t generation);
bool life_observe(life_operation_t *,uint64_t id,uint64_t generation,
                  bool worker_reaped,bool release_confirmed,
                  bool commit_confirmed,int error);
bool life_deadline(life_operation_t *,uint64_t now_ms);
bool life_safe(const life_operation_t *);
radio_error_t life_error(const life_operation_t *);
#endif
