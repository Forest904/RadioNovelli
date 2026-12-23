#include "src/application/runtime/internal.h"

void app_runtime_bind_camera(app_runtime_t *runtime,void *context,
                             bool (*command)(void *,unsigned,unsigned))
{
    if(runtime) {
        runtime->camera.context=context;
        runtime->camera.command=command;
    }
}

void app_runtime_capture_visibility(app_runtime_t *r,resource_service_t service,bool visible)
{
    int slot=runtime_capture_slot(service);
    if(slot>=0) r->captures[slot].visible=visible;
}
app_capture_status_t app_runtime_capture_status(const app_runtime_t *r,resource_service_t service)
{
    int slot=runtime_capture_slot(service);
    return slot>=0?r->captures[slot]:(app_capture_status_t){0};
}
void app_runtime_capture_observed(app_runtime_t *r,resource_service_t service,bool available,bool busy,bool safe,bool preview)
{
    int slot=runtime_capture_slot(service);
    if(slot<0) return;
    app_capture_status_t *status=&r->captures[slot];
    if(service==SERVICE_CAMERA && r->capture_token[slot] && preview && r->preview.snapshot.state==VIDEO_IDLE) {
        video_begin(&r->preview,(video_source_t){.kind=VIDEO_CAMERA},(UINT64_C(1)<<63)|r->capture_token[slot]);
        video_observe(&r->preview,(video_event_t){.id=r->preview.snapshot.id,.state=VIDEO_PLAYING,
            .observed=VIDEO_RUNNING});
    }
    status->available=available; status->busy=busy; status->safe=safe; status->preview=preview;
}
void app_runtime_capture_notice(app_runtime_t *r,resource_service_t service,const char *notice)
{
    int slot=runtime_capture_slot(service);
    if(slot>=0) snprintf(r->captures[slot].notice,sizeof(r->captures[slot].notice),"%s",notice?notice:"");
}
void app_runtime_capture_defer_power(app_runtime_t *r,resource_service_t service,input_action_t action)
{
    int slot=runtime_capture_slot(service);
    if(slot>=0) r->captures[slot].deferred_power=(unsigned)action+1;
}
bool app_runtime_capture_take_power(app_runtime_t *r,resource_service_t service,input_action_t *action)
{
    int slot=runtime_capture_slot(service);
    if(slot<0 || !r->captures[slot].deferred_power || r->captures[slot].busy ||
       !r->captures[slot].safe || r->captures[slot].preview) return false;
    *action=(input_action_t)(r->captures[slot].deferred_power-1);
    r->captures[slot].deferred_power=0; return true;
}
bool app_runtime_capture_blocks(const app_runtime_t *r,resource_service_t service)
{
    app_capture_status_t status=app_runtime_capture_status(r,service);
    return app_runtime_capture_transition(r,service).operation || status.busy || !status.safe || status.preview;
}
bool app_runtime_capture_wait(app_runtime_t *runtime,resource_service_t service,
                              app_capture_transition_t intent,uint32_t now_ms)
{
    int slot=runtime_capture_slot(service);
    if(!runtime || slot<0 || !intent.operation ||
       runtime->capture_transition[slot].operation ||
       runtime->controls->power!=CONTROL_AWAKE) return false;
    app_runtime_stop(runtime,now_ms);
    uint64_t generation=runtime->capture_transition[slot].generation+1;
    intent.generation=generation?generation:1;
    intent.started_at=now_ms;
    runtime->capture_transition[slot]=intent;
    app_runtime_capture_notice(runtime,service,NULL);
    return true;
}

app_capture_transition_t app_runtime_capture_transition(const app_runtime_t *runtime,resource_service_t service)
{
    int slot=runtime_capture_slot(service);
    return runtime && slot>=0?runtime->capture_transition[slot]:(app_capture_transition_t){0};
}

void app_runtime_capture_cancel(app_runtime_t *runtime,resource_service_t service)
{
    int slot=runtime_capture_slot(service);
    if(!runtime || slot<0 || !runtime->capture_transition[slot].operation) return;
    runtime->capture_transition[slot].operation=0;
    app_runtime_capture_cancel_pending(runtime,service);
}

void app_runtime_capture_complete(app_runtime_t *runtime,resource_service_t service,uint64_t generation)
{
    int slot=runtime_capture_slot(service);
    if(runtime && slot>=0 && runtime->capture_transition[slot].generation==generation)
        app_runtime_capture_cancel(runtime,service);
}

bool app_runtime_camera(app_runtime_t *runtime,unsigned action,unsigned item)
{
    if(!runtime || !runtime->camera.command) return false;
    app_transport_t intent={.kind=APP_TRANSPORT_CAMERA,
        .context=runtime->camera.context,.dispatch.camera=runtime->camera.command,
        .action=action,.item=item};
    return action==CAM_CANCEL || action==CAM_FINISH || action==CAM_PREVIEW_STOP?
        runtime_post_cancel(runtime,intent):runtime_post(runtime,intent);
}

void app_runtime_bind_microphone(app_runtime_t *runtime,void *refresh_context,
    bool (*refresh)(void *),void *cancel_context,void (*cancel)(void *))
{
    if(!runtime) return;
    runtime->microphone.refresh_context=refresh_context;
    runtime->microphone.refresh=refresh;
    runtime->microphone.cancel_context=cancel_context;
    runtime->microphone.cancel=cancel;
}

bool app_runtime_microphone_refresh(app_runtime_t *runtime)
{
    if(!runtime || !runtime->microphone.refresh) return false;
    return runtime_post(runtime,(app_transport_t){.kind=APP_TRANSPORT_MICROPHONE,
        .context=runtime->microphone.refresh_context,
        .dispatch.microphone=runtime->microphone.refresh});
}

void app_runtime_microphone_cancel(app_runtime_t *runtime)
{
    app_runtime_capture_cancel(runtime,SERVICE_MICROPHONE);
    /* This adapter sets an atomic cancellation flag and never waits for I/O. */
    if(runtime && runtime->microphone.cancel)
        runtime->microphone.cancel(runtime->microphone.cancel_context);
}

int runtime_capture_slot(resource_service_t service)
{
    return service==SERVICE_CAMERA?0:service==SERVICE_MICROPHONE?1:-1;
}

uint64_t app_runtime_capture_request(app_runtime_t *runtime,resource_service_t service,
                                     uint64_t generation)
{
    int slot=runtime_capture_slot(service);
    if(!runtime || !runtime->resources || slot<0 ||
       runtime->controls->power!=CONTROL_AWAKE) return 0;
    if(!generation) generation=1;
    if(runtime->capture_token[slot]) {
        if(resources_valid(runtime->resources,service,
            runtime->capture_generation[slot],runtime->capture_token[slot]))
            return runtime->capture_token[slot];
        if(resources_active(runtime->resources,service)) return 0;
        if(service==SERVICE_CAMERA && runtime->preview.snapshot.state==VIDEO_UNCERTAIN)
            video_observe(&runtime->preview,(video_event_t){.id=runtime->preview.snapshot.id,
                .state=VIDEO_RELEASING,.released=VIDEO_RELEASE_DISPLAY});
        runtime->capture_token[slot]=0; /* A separately confirmed release. */
    }
    resource_mask_t mask=service==SERVICE_CAMERA?
        RESOURCE_CAMERA|RESOURCE_P4|RESOURCE_DISPLAY_VIDEO:
        RESOURCE_MICROPHONE|RESOURCE_AUDIO|RESOURCE_P4;
    resource_grant_t grant=resources_request(runtime->resources,service,generation,mask,true);
    runtime->capture_generation[slot]=generation;
    if(grant.result==RESOURCE_GRANTED)
        runtime->capture_token[slot]=grant.token;
    return runtime->capture_token[slot];
}

uint64_t app_runtime_capture_token(const app_runtime_t *runtime,resource_service_t service)
{
    int slot=runtime_capture_slot(service);
    return runtime && slot>=0?runtime->capture_token[slot]:0;
}

void app_runtime_capture_release(app_runtime_t *runtime,resource_service_t service,
                                 bool release_confirmed)
{
    int slot=runtime_capture_slot(service);
    if(!runtime || !runtime->resources || slot<0 || !runtime->capture_token[slot]) return;
    uint64_t token=runtime->capture_token[slot];
    bool done=runtime_finish_lease(runtime->resources,service,token,release_confirmed);
    if(service==SERVICE_CAMERA && runtime->preview.snapshot.id==((UINT64_C(1)<<63)|token)) {
        video_observe(&runtime->preview,(video_event_t){.id=runtime->preview.snapshot.id,.state=done && release_confirmed?VIDEO_RELEASING:VIDEO_UNCERTAIN,
            .released=done && release_confirmed?VIDEO_RELEASE_DISPLAY:0});
    }
    if(done && release_confirmed)
        runtime->capture_token[slot]=0;
}

void app_runtime_capture_cancel_pending(app_runtime_t *runtime,resource_service_t service)
{
    int slot=runtime_capture_slot(service);
    if(runtime && runtime->resources && slot>=0 && !runtime->capture_token[slot])
        resources_cancel_pending(runtime->resources,service,runtime->capture_generation[slot]);
}
