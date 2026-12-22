#ifndef RADIO_BLUETOOTH_RUNNER_H
#define RADIO_BLUETOOTH_RUNNER_H
#include "src/application/runtime.h"
#include "src/platform/connectivity/bluetooth_worker.h"
#include "src/platform/connectivity/linux_bluetooth.h"

typedef struct {
    bluetooth_t service;
    linux_bluetooth_t backend;
    bool started;
} bluetooth_runner_t;

bool bluetooth_runner_start(bluetooth_runner_t *runner);
void bluetooth_runner_bind(bluetooth_runner_t *runner,app_runtime_t *runtime);
bool bluetooth_runner_step(bluetooth_runner_t *runner);
const bt_state_t *bluetooth_runner_state(const bluetooth_runner_t *runner);
bool bluetooth_runner_close(bluetooth_runner_t *runner);
#endif
