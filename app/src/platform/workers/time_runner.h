#ifndef RADIO_TIME_RUNNER_H
#define RADIO_TIME_RUNNER_H

#include "src/platform/workers/app_runner.h"
#include "src/platform/workers/time_status.h"

typedef struct {
    app_runner_t runner;
    pthread_mutex_t mutex;
    time_status_t status;
    uint64_t revision;
    bool started;
} time_runner_t;
typedef struct {
    time_status_t status;
    uint64_t revision;
    app_snapshot_t operation;
} time_runner_snapshot_t;

bool time_runner_start(time_runner_t *runner,const time_status_t *initial);
app_submit_result_t time_runner_submit(time_runner_t *runner,app_command_kind_t kind,
                                       unsigned value);
app_submit_result_t time_runner_set(time_runner_t *runner,const char *value);
time_runner_snapshot_t time_runner_snapshot(time_runner_t *runner);
bool time_runner_close(time_runner_t *runner);

#endif
