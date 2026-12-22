#ifndef RADIO_PERSONAL_RUNNER_H
#define RADIO_PERSONAL_RUNNER_H
#include "src/application/runtime.h"
#include "src/core/preferences/personal.h"
#include "src/platform/storage/preferences_writer.h"

typedef struct {
    preferences_writer_t writer;
    personal_t committed,job_snapshot;
    personal_t *value;
    personal_record_t kind;
    uint64_t generation;
    bool requested;
} personal_runner_t;

void personal_runner_init(personal_runner_t *runner,personal_t *value,bool persistent);
bool personal_runner_step(personal_runner_t *runner,app_runtime_t *app);
void personal_runner_drain(personal_runner_t *runner,app_runtime_t *app);
#endif
