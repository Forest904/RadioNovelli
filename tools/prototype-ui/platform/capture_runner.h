#ifndef RADIO_CAPTURE_RUNNER_H
#define RADIO_CAPTURE_RUNNER_H

#include "application/runtime.h"
#include "camera/client.h"
#include "microphone/microphone.h"
#include "ui/view.h"

typedef void (*capture_power_action_t)(void *,input_action_t,int,uint32_t);

void capture_runner_microphone_step(app_runtime_t *runtime,radio_view_t *view,
    mic_service_t *microphone,camera_client_t *camera,bool scan_running,
    bool scan_failed_release,uint32_t now_ms,void *power_context,
    capture_power_action_t power_action,void *archive_context,
    void (*archive_poll)(void *));
bool capture_runner_camera_step(app_runtime_t *runtime,radio_view_t *view,
    camera_client_t *camera,bool scan_running,bool scan_failed_release,
    uint32_t now_ms,void *power_context,capture_power_action_t power_action,
    void *archive_context,void (*archive_poll)(void *));

#endif
