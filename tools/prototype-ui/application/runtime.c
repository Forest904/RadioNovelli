#include "application/runtime.h"
#include <string.h>

static bool post(app_runtime_t *runtime,app_transport_t intent);

void app_runtime_init(app_runtime_t *runtime, player_t *player,
                      controls_t *controls, resource_arbiter_t *resources)
{
    memset(runtime,0,sizeof(*runtime));
    app_coordinator_init(&runtime->coordinator);
    runtime->player=player;
    runtime->controls=controls;
    runtime->resources=resources;
}

void app_runtime_step(app_runtime_t *runtime, uint32_t now_ms)
{
    if(runtime->time.snapshot)
        runtime->time.observed=runtime->time.snapshot(runtime->time.context);
    for(unsigned budget=0;runtime->transport_count && budget<8;++budget) {
        app_transport_t intent=runtime->transports[runtime->transport_head];
        app_command_t request;
        if(!app_take_command(&runtime->coordinator,&request)) break;
        memset(&runtime->transports[runtime->transport_head],0,sizeof(intent));
        runtime->transport_head=(runtime->transport_head+1)%APP_TRANSPORT_CAPACITY;
        --runtime->transport_count;
        bool accepted=false;
        if(request.id!=intent.id || request.generation!=intent.generation) {
            memset(&intent,0,sizeof(intent));
            continue;
        }
        (void)app_post_event(&runtime->coordinator,(app_event_t){APP_EVENT_STARTED,
            request.kind,request.id,request.generation,0});
        app_step(&runtime->coordinator,now_ms);
        switch(intent.kind) {
        case APP_TRANSPORT_MEDIA:
            accepted=intent.dispatch.media(intent.context,(cd_command_t)intent.action); break;
        case APP_TRANSPORT_SCAN: case APP_TRANSPORT_CANCEL:
            intent.dispatch.signal(intent.context); accepted=true; break;
        case APP_TRANSPORT_BLUETOOTH:
            accepted=intent.dispatch.bluetooth(intent.context,(bt_action_t)intent.action,intent.path); break;
        case APP_TRANSPORT_WIFI:
            accepted=intent.dispatch.wifi(intent.context,(wifi_action_t)intent.action,
                intent.has_network?&intent.network:NULL,intent.has_text?intent.text:NULL); break;
        case APP_TRANSPORT_CELLULAR:
            accepted=intent.dispatch.cellular(intent.context,(cellular_action_t)intent.action,
                intent.has_text?intent.text:NULL); break;
        case APP_TRANSPORT_CAMERA:
            accepted=intent.dispatch.camera(intent.context,intent.action,request.item); break;
        case APP_TRANSPORT_MICROPHONE:
            accepted=intent.dispatch.microphone(intent.context); break;
        }
        (void)app_post_event(&runtime->coordinator,(app_event_t){
            request.kind==APP_CANCEL?(accepted?APP_EVENT_RELEASED:APP_EVENT_UNCERTAIN):
                accepted?APP_EVENT_OBSERVED:APP_EVENT_FAILED,
            request.kind,request.id,request.generation,0});
        app_step(&runtime->coordinator,now_ms);
        memset(&intent,0,sizeof(intent));
    }
    if(runtime->controls->power==CONTROL_AWAKE)
        resources_resume(runtime->resources);
    else if(!runtime->resources->suspended)
        resources_suspend(runtime->resources);
    player_poll(runtime->player,now_ms);
    if(runtime->stop_pending && runtime->player->status==PLAYER_STOPPED &&
       !runtime->player->owned && !runtime->player->queued) {
        (void)app_post_event(&runtime->coordinator,(app_event_t){APP_EVENT_RELEASED,
            APP_STOP,runtime->stop_id,runtime->stop_generation,0});
        app_step(&runtime->coordinator,now_ms);
        runtime->stop_pending=false;
    }
    if(runtime->after_stop_pending && !runtime->stop_pending &&
       runtime->controls->power==CONTROL_AWAKE) {
        if(post(runtime,runtime->after_stop)) runtime->after_stop_pending=false;
    }
    for(unsigned i=0;i<APP_EXTERNAL_COUNT;++i)
        if(runtime->external[i].observe)
            app_observe_external(&runtime->coordinator,(app_external_kind_t)i,
                runtime->external[i].observe(runtime->external[i].context,now_ms));
    controls_tick(runtime->controls,now_ms);
}

bool app_runtime_play(app_runtime_t *runtime,radio_source_t source,unsigned item,
                      uint32_t now_ms,app_play_guard_t guard)
{
    if(!runtime || runtime->controls->power!=CONTROL_AWAKE ||
       runtime->stop_pending ||
       !app_snapshot(&runtime->coordinator).can_start ||
       (source==RADIO_DAB && guard.dab_legacy_unverified) ||
       (source==RADIO_WEB && guard.web_network_busy) ||
       (runtime->resources && resources_active(runtime->resources,SERVICE_CAMERA)) ||
       (runtime->resources && resources_active(runtime->resources,SERVICE_MICROPHONE))) return false;
    return player_request(runtime->player,source,item,now_ms);
}

void app_runtime_stop(app_runtime_t *runtime,uint32_t now_ms)
{
    if(runtime) {
        memset(runtime->transports,0,sizeof(runtime->transports));
        runtime->transport_head=runtime->transport_count=0;
        runtime->after_stop_pending=false;
        uint64_t id=0;
        if(app_submit(&runtime->coordinator,APP_STOP,0,0,&id)==APP_ACCEPTED) {
            app_command_t stop;
            if(app_take_command(&runtime->coordinator,&stop)) {
                runtime->stop_id=stop.id;
                runtime->stop_generation=stop.generation;
                runtime->stop_pending=true;
                (void)app_post_event(&runtime->coordinator,(app_event_t){
                    APP_EVENT_STARTED,APP_STOP,stop.id,stop.generation,0});
                app_step(&runtime->coordinator,now_ms);
            }
        }
        player_stop(runtime->player,now_ms);
    }
}

void app_runtime_control(app_runtime_t *runtime,input_action_t action,int value,
                         uint32_t now_ms)
{
    if(runtime) {
        if(action==INPUT_POWER_SHORT || action==INPUT_POWER_LONG)
            app_runtime_stop(runtime,now_ms);
        controls_apply(runtime->controls,runtime->player,action,value,now_ms);
    }
}

bool app_runtime_capture_expired(const app_runtime_t *runtime,uint32_t now_ms,
                                 uint32_t requested_at_ms,bool scan_failed_release)
{
    return !runtime || now_ms-requested_at_ms>15000 ||
        runtime->player->status==PLAYER_FAULT || scan_failed_release;
}

static app_command_kind_t intent_kind(const app_transport_t *intent)
{
    if(intent->kind==APP_TRANSPORT_CANCEL ||
       (intent->kind==APP_TRANSPORT_CELLULAR &&
        (intent->action==CELL_CANCEL || intent->action==CELL_DISABLE))) return APP_CANCEL;
    if(intent->kind==APP_TRANSPORT_BLUETOOTH) return APP_BLUETOOTH;
    if(intent->kind==APP_TRANSPORT_CAMERA) return APP_CAMERA;
    if(intent->kind==APP_TRANSPORT_MICROPHONE) return APP_MICROPHONE;
    if(intent->kind==APP_TRANSPORT_WIFI || intent->kind==APP_TRANSPORT_CELLULAR)
        return APP_NETWORK;
    return APP_MEDIA;
}

static bool post(app_runtime_t *runtime,app_transport_t intent)
{
    if(!runtime || (runtime->controls->power!=CONTROL_AWAKE &&
       intent_kind(&intent)!=APP_CANCEL) ||
       runtime->transport_count==APP_TRANSPORT_CAPACITY) return false;
    uint64_t id=0;
    app_command_kind_t kind=intent_kind(&intent);
    if(app_submit(&runtime->coordinator,kind,0,intent.item,&id)!=APP_ACCEPTED) return false;
    intent.id=id; intent.generation=runtime->coordinator.state.generation;
    runtime->transports[(runtime->transport_head+runtime->transport_count)%APP_TRANSPORT_CAPACITY]=intent;
    ++runtime->transport_count;
    if(runtime->transport_count>runtime->transport_high_water)
        runtime->transport_high_water=runtime->transport_count;
    return true;
}

bool app_runtime_media(app_runtime_t *runtime,void *context,
                       bool (*command)(void *,cd_command_t),cd_command_t action)
{
    if(!command) return false;
    return post(runtime,(app_transport_t){.kind=APP_TRANSPORT_MEDIA,.context=context,
        .dispatch.media=command,.action=(unsigned)action});
}

bool app_runtime_media_after_stop(app_runtime_t *runtime,void *context,
                                  bool (*command)(void *,cd_command_t),cd_command_t action,
                                  uint32_t now_ms)
{
    if(!runtime || !command || runtime->controls->power!=CONTROL_AWAKE) return false;
    app_runtime_stop(runtime,now_ms);
    runtime->after_stop=(app_transport_t){.kind=APP_TRANSPORT_MEDIA,.context=context,
        .dispatch.media=command,.action=(unsigned)action};
    runtime->after_stop_pending=true;
    return true;
}

bool app_runtime_signal(app_runtime_t *runtime,void *context,
                        void (*command)(void *),bool cancel)
{
    if(!command) return false;
    if(cancel && runtime && runtime->stop_pending) {
        /* Scan cancellation only flips intent/atomic flags and must remain
         * effective while the player release owns the priority slot. */
        command(context);
        return true;
    }
    if(cancel && runtime && runtime->coordinator.state.stopping &&
       runtime->coordinator.state.desired==APP_CANCEL) return true;
    if(cancel && runtime) {
        memset(runtime->transports,0,sizeof(runtime->transports));
        runtime->transport_head=runtime->transport_count=0;
    }
    return post(runtime,(app_transport_t){.kind=cancel?APP_TRANSPORT_CANCEL:APP_TRANSPORT_SCAN,
        .context=context,.dispatch.signal=command});
}

bool app_runtime_bluetooth(app_runtime_t *runtime,bt_port_t port,
                            bt_action_t action,const char *path)
{
    if(!port.request || (path && strlen(path)>=sizeof(((app_transport_t *)0)->path))) return false;
    app_transport_t intent={.kind=APP_TRANSPORT_BLUETOOTH,.context=port.context,
        .dispatch.bluetooth=port.request,.action=(unsigned)action};
    if(path) strcpy(intent.path,path);
    return post(runtime,intent);
}

bool app_runtime_wifi(app_runtime_t *runtime,wifi_port_t port,wifi_action_t action,
                      const wifi_network_t *network,const char *value)
{
    if(!port.request || (value && strlen(value)>=WIFI_SECRET_SIZE)) return false;
    app_transport_t intent={.kind=APP_TRANSPORT_WIFI,.context=port.context,
        .dispatch.wifi=port.request,.action=(unsigned)action,
        .has_network=network!=NULL,.has_text=value!=NULL};
    if(network) intent.network=*network;
    if(value) strcpy(intent.text,value);
    bool accepted=post(runtime,intent);
    memset(&intent,0,sizeof(intent));
    return accepted;
}

bool app_runtime_cellular(app_runtime_t *runtime,cellular_port_t port,
                          cellular_action_t action,const char *value)
{
    if(!port.request || (value && strlen(value)>=WIFI_SECRET_SIZE)) return false;
    if(runtime && runtime->stop_pending &&
       (action==CELL_CANCEL || action==CELL_DISABLE))
        return port.request(port.context,action,value);
    if(runtime && (action==CELL_CANCEL || action==CELL_DISABLE) &&
       runtime->coordinator.state.stopping &&
       runtime->coordinator.state.desired==APP_CANCEL) return true;
    app_transport_t intent={.kind=APP_TRANSPORT_CELLULAR,.context=port.context,
        .dispatch.cellular=port.request,.action=(unsigned)action,.has_text=value!=NULL};
    if(value) strcpy(intent.text,value);
    if((action==CELL_CANCEL || action==CELL_DISABLE) && runtime) {
        memset(runtime->transports,0,sizeof(runtime->transports));
        runtime->transport_head=runtime->transport_count=0;
    }
    bool accepted=post(runtime,intent);
    memset(&intent,0,sizeof(intent));
    return accepted;
}

bool app_runtime_cellular_after_stop(app_runtime_t *runtime,cellular_port_t port,
                                     cellular_action_t action,uint32_t now_ms)
{
    if(!runtime || !port.request || runtime->controls->power!=CONTROL_AWAKE ||
       action==CELL_CANCEL) return false;
    app_runtime_stop(runtime,now_ms);
    runtime->after_stop=(app_transport_t){.kind=APP_TRANSPORT_CELLULAR,
        .context=port.context,.dispatch.cellular=port.request,.action=(unsigned)action};
    runtime->after_stop_pending=true;
    return true;
}

bool app_runtime_cellular_pending(const app_runtime_t *runtime)
{ return runtime && runtime->after_stop_pending &&
    runtime->after_stop.kind==APP_TRANSPORT_CELLULAR; }

bool app_runtime_camera(app_runtime_t *runtime,void *context,
                        bool (*command)(void *,unsigned,unsigned),
                        unsigned action,unsigned item)
{
    if(!command) return false;
    return post(runtime,(app_transport_t){.kind=APP_TRANSPORT_CAMERA,.context=context,
        .dispatch.camera=command,.action=action,.item=item});
}

bool app_runtime_microphone(app_runtime_t *runtime,void *context,
                            bool (*command)(void *))
{
    if(!command) return false;
    return post(runtime,(app_transport_t){.kind=APP_TRANSPORT_MICROPHONE,
        .context=context,.dispatch.microphone=command});
}

void app_runtime_microphone_cancel(app_runtime_t *runtime,void *context,
                                   void (*cancel)(void *))
{
    (void)runtime;
    /* This adapter sets an atomic cancellation flag and never waits for I/O. */
    if(cancel) cancel(context);
}

void app_runtime_wake(app_runtime_t *runtime)
{
    if(runtime) controls_wake(runtime->controls);
}

bool app_runtime_wake_if_ready(app_runtime_t *runtime,bool requested,bool scan_running)
{
    if(!runtime || runtime->controls->power!=CONTROL_STANDBY ||
       !app_wake_ready(requested,runtime->player->owned,scan_running,
                       runtime->player->status==PLAYER_STOPPING,
                       runtime->player->status==PLAYER_FAULT)) return false;
    controls_wake(runtime->controls);
    return true;
}

bool app_runtime_display_should_dim(const app_runtime_t *runtime,bool already_dimmed,
                                    bool camera_pending,bool camera_busy,bool microphone_busy,
                                    unsigned timeout_seconds,uint32_t now_ms,
                                    uint32_t last_activity_ms)
{
    return runtime && runtime->controls->power==CONTROL_AWAKE && !already_dimmed &&
        !camera_pending && !camera_busy && !microphone_busy && timeout_seconds &&
        now_ms-last_activity_ms>=timeout_seconds*1000U;
}

bool app_runtime_shutdown_notice_due(const app_runtime_t *runtime,uint32_t now_ms,
                                     uint32_t notice_started_ms)
{
    return runtime && runtime->controls->power==CONTROL_SHUTDOWN_PREVIEW &&
        now_ms-notice_started_ms>=2000;
}

void app_runtime_bind_external(app_runtime_t *runtime,app_external_kind_t kind,
                               void *context,app_snapshot_t (*observe)(void *,uint32_t))
{
    if(!runtime || kind>=APP_EXTERNAL_COUNT) return;
    runtime->external[kind].context=context;
    runtime->external[kind].observe=observe;
}

bool app_runtime_resource_active(const app_runtime_t *runtime,resource_service_t service)
{
    return runtime && runtime->resources && resources_active(runtime->resources,service);
}

void app_runtime_bind_time(app_runtime_t *runtime,void *context,
                           bool (*submit)(void *,app_command_kind_t,unsigned,const char *),
                           time_status_t (*snapshot)(void *))
{
    if(!runtime) return;
    runtime->time.context=context;
    runtime->time.submit=submit;
    runtime->time.snapshot=snapshot;
    if(snapshot) runtime->time.observed=snapshot(context);
}

bool app_runtime_time(app_runtime_t *runtime,app_command_kind_t kind,unsigned value,
                      const char *text)
{
    if(!runtime || !runtime->time.submit || runtime->controls->power!=CONTROL_AWAKE)
        return false;
    if(kind!=APP_TIME_READ && kind!=APP_TIME_SET && kind!=APP_TIME_ATTEST &&
       kind!=APP_TIME_NETWORK && kind!=APP_TIME_ZONE) return false;
    return runtime->time.submit(runtime->time.context,kind,value,text);
}

time_status_t app_runtime_time_snapshot(const app_runtime_t *runtime)
{ return runtime?runtime->time.observed:(time_status_t){0}; }
bool app_runtime_time_available(const app_runtime_t *runtime)
{ return runtime && runtime->time.submit && runtime->time.snapshot; }
