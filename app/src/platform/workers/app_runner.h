#ifndef RADIO_APPLICATION_RUNNER_H
#define RADIO_APPLICATION_RUNNER_H

#include "src/application/playback/coordinator.h"
#include <pthread.h>
#include "src/application/lifecycle/lifecycle.h"

/* Dispatch runs only on the runner thread. It must return one immediate
 * outcome; delayed service completions use app_runner_event(). */
typedef app_event_kind_t (*app_dispatch_t)(void *context,const app_command_t *command,
                                           uint64_t *lease_token);
typedef struct {
    pthread_mutex_t mutex;
    pthread_cond_t wake;
    pthread_t thread;
    life_operation_t release;
    app_coordinator_t coordinator;
    app_dispatch_t dispatch;
    void *context;
    bool started, closing, exited;
} app_runner_t;

bool app_runner_start(app_runner_t *runner,app_dispatch_t dispatch,void *context);
app_submit_result_t app_runner_submit(app_runner_t *runner,app_command_kind_t kind,
                                      int32_t value,unsigned item,uint64_t *id);
app_submit_result_t app_runner_submit_text(app_runner_t *runner,app_command_kind_t kind,
                                           const char *value,uint64_t *id);
bool app_runner_event(app_runner_t *runner,app_event_t event);
app_snapshot_t app_runner_snapshot(app_runner_t *runner);
/* Call after UI teardown. This can wait for a blocked adapter; R04 will
 * define process isolation for kernel calls that cannot be interrupted. */
bool app_runner_close(app_runner_t *runner);

#endif
