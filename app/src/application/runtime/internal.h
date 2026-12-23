#ifndef RADIO_RUNTIME_INTERNAL_H
#define RADIO_RUNTIME_INTERNAL_H
#include "src/application/runtime.h"
#include "components/camera/camera.h"
#include <stdio.h>
#include <string.h>

void runtime_video_init(app_runtime_t *);
void runtime_media_step(app_runtime_t *runtime,uint32_t now);
int runtime_capture_slot(resource_service_t service);
void runtime_observe_dispatch(app_runtime_t *runtime,const app_transport_t *intent,
                             app_dispatch_state_t state);
void runtime_dispatch_intent(app_runtime_t *runtime,app_transport_t intent,uint32_t now_ms);
bool runtime_post(app_runtime_t *runtime,app_transport_t intent);
bool runtime_post_cancel(app_runtime_t *runtime,app_transport_t intent);
bool runtime_finish_lease(resource_arbiter_t *resources,resource_service_t service,
                         uint64_t token,bool confirmed);
void runtime_publish(app_runtime_t *runtime,app_event_t event,uint32_t now_ms);
#endif
