#ifndef RADIO_CAPTURE_RUNNER_H
#define RADIO_CAPTURE_RUNNER_H

#include "src/application/runtime.h"
#include "components/camera/client.h"
#include "components/microphone/microphone.h"

typedef void (*capture_power_action_t)(void *,input_action_t,int,uint32_t);

typedef struct {
    resource_arbiter_t *resources;
    camera_client_t *camera;
    app_runtime_t *application;
    uint64_t token,generation;
    uint32_t serial;
    unsigned operation,id;
    bool pending;
} camera_archive_runner_t;
typedef struct {
    resource_arbiter_t *resources;
    mic_service_t *microphone;
    uint64_t token,generation;
    unsigned revision;
    bool pending;
} microphone_archive_runner_t;

bool capture_runner_camera_intent(void *context,unsigned operation,unsigned id);
void capture_runner_camera_archive_poll(void *context);
void capture_runner_camera_archive_close(camera_archive_runner_t *runner,bool safe);
bool capture_runner_microphone_refresh(void *context);
void capture_runner_microphone_archive_poll(void *context);
void capture_runner_microphone_archive_close(microphone_archive_runner_t *runner,bool safe);

mic_snapshot_t capture_runner_microphone_step(app_runtime_t *runtime,
    mic_service_t *microphone,camera_client_t *camera,bool scan_running,
    bool scan_failed_release,uint32_t now_ms,void *power_context,
    capture_power_action_t power_action,void *archive_context,
    void (*archive_poll)(void *));
bool capture_runner_camera_step(app_runtime_t *runtime,
    camera_client_t *camera,bool scan_running,bool scan_failed_release,
    uint32_t now_ms,void *power_context,capture_power_action_t power_action,
    void *archive_context,void (*archive_poll)(void *));

#endif
