#ifndef RADIO_PREFERENCES_RUNNER_H
#define RADIO_PREFERENCES_RUNNER_H

#include "src/application/runtime.h"
#include "src/platform/storage/preferences_writer.h"

typedef struct {
    preferences_writer_t writer;
    radio_preferences_t committed,pending;
    uint32_t changed_at;
    bool saved_once,main_present;
} preferences_runner_t;

void preferences_runner_init(preferences_runner_t *runner,radio_preferences_t initial,bool main_present);
app_save_state_t preferences_runner_step(preferences_runner_t *runner,app_runtime_t *runtime,
    radio_preferences_t current,bool cache_pending,uint32_t now_ms);
void preferences_runner_drain(preferences_runner_t *runner,app_runtime_t *runtime);
void preferences_runner_final(preferences_runner_t *runner,app_runtime_t *runtime,
    radio_preferences_t current,uint32_t now_ms);
bool preferences_runner_blocked(const preferences_runner_t *runner);

#endif
