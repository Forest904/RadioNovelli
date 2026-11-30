#include "application/runtime.h"
#include <string.h>

static bool post(app_runtime_t *runtime,app_transport_t intent);

static bool finish_lease(resource_arbiter_t *resources,resource_service_t service,
                         uint64_t token,bool confirmed)
{
    if(!resources_release_request(resources,service,token)) return false;
    return confirmed?resources_release_confirm(resources,service,token):
        resources_uncertain(resources,service,token);
}

/* The application step is the sole consumer of this coordinator. Make room
 * for a terminal event before publishing it; losing a release would leave
 * Stop pending even though the player has already relinquished its lease. */
static void publish(app_runtime_t *runtime,app_event_t event,uint32_t now_ms)
{
    if(!app_post_event(&runtime->coordinator,event)) {
        app_step(&runtime->coordinator,now_ms);
        (void)app_post_event(&runtime->coordinator,event);
    }
    app_step(&runtime->coordinator,now_ms);
}

void app_runtime_init(app_runtime_t *runtime, player_t *player,
                      controls_t *controls, resource_arbiter_t *resources)
{
    memset(runtime,0,sizeof(*runtime));
    app_coordinator_init(&runtime->coordinator);
    runtime->player=player;
    runtime->controls=controls;
    runtime->resources=resources;
    runtime->system=system_snapshot_initial();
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
        publish(runtime,(app_event_t){APP_EVENT_STARTED,
            request.kind,request.id,request.generation,0},now_ms);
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
        publish(runtime,(app_event_t){
            request.kind==APP_CANCEL?(accepted?APP_EVENT_RELEASED:APP_EVENT_UNCERTAIN):
                accepted?APP_EVENT_OBSERVED:APP_EVENT_FAILED,
            request.kind,request.id,request.generation,0},now_ms);
        memset(&intent,0,sizeof(intent));
    }
    if(runtime->controls->power==CONTROL_AWAKE)
        resources_resume(runtime->resources);
    else if(!runtime->resources->suspended)
        resources_suspend(runtime->resources);
    player_poll(runtime->player,now_ms);
    if(runtime->stop_pending && runtime->player->status==PLAYER_STOPPED &&
       !runtime->player->owned && !runtime->player->queued) {
        publish(runtime,(app_event_t){APP_EVENT_RELEASED,
            APP_STOP,runtime->stop_id,runtime->stop_generation,0},now_ms);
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
       runtime->stop_pending || runtime->scan_rescan_requested ||
       !app_snapshot(&runtime->coordinator).can_start ||
       (source==RADIO_DAB && guard.dab_legacy_unverified) ||
       (source==RADIO_DAB && runtime->dab_revision && guard.dab_revision!=runtime->dab_revision) ||
       (source==RADIO_WEB && guard.web_network_busy) ||
       (runtime->resources && resources_active(runtime->resources,SERVICE_CAMERA)) ||
       (runtime->resources && resources_active(runtime->resources,SERVICE_MICROPHONE))) return false;
    return player_request(runtime->player,source,item,now_ms);
}

void app_runtime_stop(app_runtime_t *runtime,uint32_t now_ms)
{
    if(runtime) {
        runtime->scan_rescan_requested=false;
        runtime->scan_cancel_requested=true;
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
                publish(runtime,(app_event_t){
                    APP_EVENT_STARTED,APP_STOP,stop.id,stop.generation,0},now_ms);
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
        if(runtime->controls->power==CONTROL_SHUTDOWN_PREVIEW &&
           !runtime->shutdown_notice_armed) {
            runtime->shutdown_notice_at=now_ms;
            runtime->shutdown_notice_armed=true;
        }
    }
}

bool app_runtime_battery(app_runtime_t *runtime,battery_guard_t *guard,
                        const battery_policy_t *policy,const energy_sample_t *sample,uint64_t now)
{
    if(!runtime || runtime->controls->power==CONTROL_SHUTDOWN_PREVIEW ||
       !battery_shutdown_due(guard,policy,sample,now)) return false;
    app_runtime_control(runtime,INPUT_POWER_LONG,0,(uint32_t)now);
    return true;
}

bool app_runtime_capture_expired(const app_runtime_t *runtime,uint32_t now_ms,
                                 uint32_t requested_at_ms,bool scan_failed_release)
{
    return !runtime || now_ms-requested_at_ms>15000 ||
        runtime->player->status==PLAYER_FAULT || scan_failed_release;
}

app_capture_plan_t app_runtime_capture_plan(const app_runtime_t *runtime,
    uint32_t now_ms,uint32_t requested_at_ms,bool scan_running,
    bool scan_failed_release,bool other_capture_busy,bool other_safe)
{
    app_capture_plan_t plan={0};
    plan.expired=app_runtime_capture_expired(runtime,now_ms,requested_at_ms,
        scan_failed_release);
    plan.ready=!plan.expired && runtime && runtime->controls->power==CONTROL_AWAKE &&
        app_capture_ready(runtime->player->owned,runtime->player->queued,
            runtime->player->status==PLAYER_STOPPING,scan_running,
            other_capture_busy,other_safe);
    return plan;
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

void app_runtime_bind_bluetooth(app_runtime_t *runtime,bt_port_t port)
{ if(runtime) runtime->bluetooth=port; }

bool app_runtime_bluetooth_available(const app_runtime_t *runtime)
{ return runtime && runtime->bluetooth.request; }

bool app_runtime_bluetooth(app_runtime_t *runtime,bt_action_t action,const char *path)
{
    bt_port_t port=runtime?runtime->bluetooth:(bt_port_t){0};
    if(!port.request || (path && strlen(path)>=sizeof(((app_transport_t *)0)->path))) return false;
    app_transport_t intent={.kind=APP_TRANSPORT_BLUETOOTH,.context=port.context,
        .dispatch.bluetooth=port.request,.action=(unsigned)action};
    if(path) strcpy(intent.path,path);
    return post(runtime,intent);
}

bool app_runtime_bluetooth_target(const bt_state_t *state,bool preferred_locked,
                                  const char preferred[18],char address[18])
{
    if(!address) return false;
    address[0]=0;
    if(!state) return false;
    for(unsigned i=0;i<state->count && i<BT_MAX_DEVICES;++i) {
        const bt_device_t *device=&state->devices[i];
        if(device->connected && device->resolved && device->sink && device->pcm &&
           (!preferred_locked || (preferred && !strcmp(preferred,device->address)))) {
            memcpy(address,device->address,18);
            address[17]=0;
            return true;
        }
    }
    return false;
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

void app_runtime_bind_camera(app_runtime_t *runtime,void *context,
                             bool (*command)(void *,unsigned,unsigned))
{
    if(runtime) {
        runtime->camera.context=context;
        runtime->camera.command=command;
    }
}

bool app_runtime_camera(app_runtime_t *runtime,unsigned action,unsigned item)
{
    if(!runtime || !runtime->camera.command) return false;
    return post(runtime,(app_transport_t){.kind=APP_TRANSPORT_CAMERA,
        .context=runtime->camera.context,.dispatch.camera=runtime->camera.command,
        .action=action,.item=item});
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
    return post(runtime,(app_transport_t){.kind=APP_TRANSPORT_MICROPHONE,
        .context=runtime->microphone.refresh_context,
        .dispatch.microphone=runtime->microphone.refresh});
}

void app_runtime_microphone_cancel(app_runtime_t *runtime)
{
    /* This adapter sets an atomic cancellation flag and never waits for I/O. */
    if(runtime && runtime->microphone.cancel)
        runtime->microphone.cancel(runtime->microphone.cancel_context);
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

void app_runtime_display_wake_control(app_runtime_t *runtime,input_action_t action,uint32_t now)
{
    if(runtime && action==INPUT_MUTE && runtime->controls->power==CONTROL_AWAKE &&
       !runtime->controls->muted)
        app_runtime_control(runtime,INPUT_MUTE,0,now);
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

bool app_runtime_shutdown_notice_due(const app_runtime_t *runtime,uint32_t now_ms)
{
    return runtime && runtime->shutdown_notice_armed &&
        runtime->controls->power==CONTROL_SHUTDOWN_PREVIEW &&
        now_ms-runtime->shutdown_notice_at>=2000;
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

bool app_runtime_scan_acquire(app_runtime_t *runtime)
{
    if(!runtime || !runtime->resources || runtime->stop_pending ||
       runtime->controls->power!=CONTROL_AWAKE) return false;
    if(runtime->scan_token) {
        if(resources_active(runtime->resources,SERVICE_SCAN)) return false;
        runtime->scan_token=0; /* A separately confirmed release. */
    }
    ++runtime->scan_generation;
    if(!runtime->scan_generation) ++runtime->scan_generation;
    resource_grant_t grant=resources_request(runtime->resources,SERVICE_SCAN,
        runtime->scan_generation,RESOURCE_TUNER,false);
    if(grant.result!=RESOURCE_GRANTED) {
        resources_cancel_pending(runtime->resources,SERVICE_SCAN,runtime->scan_generation);
        return false;
    }
    runtime->scan_token=grant.token;
    return true;
}

void app_runtime_scan_rescan(app_runtime_t *runtime,uint32_t now_ms)
{
    if(!runtime || runtime->controls->power!=CONTROL_AWAKE) return;
    app_runtime_stop(runtime,now_ms);
    runtime->scan_cancel_requested=false;
    runtime->scan_rescan_requested=true;
    runtime->scan_mode=0;
}

void app_runtime_dab_refresh(app_runtime_t *runtime,uint32_t now_ms,bool rebuild)
{
    if(!runtime || runtime->controls->power!=CONTROL_AWAKE) return;
    app_runtime_scan_rescan(runtime,now_ms);
    runtime->scan_mode=rebuild?2:1;
    runtime->dab_verified=false;
    ++runtime->dab_revision;
}

bool app_runtime_scan_rescan_pending(const app_runtime_t *runtime)
{ return runtime && runtime->scan_rescan_requested; }

void app_runtime_scan_rescan_ack(app_runtime_t *runtime)
{ if(runtime) runtime->scan_rescan_requested=false; }

bool app_runtime_scan_observe(app_runtime_t *runtime,bool running,bool complete,
                              bool failed,bool cache_loaded,bool cache_error)
{
    if(!runtime) return false;
    app_scan_snapshot_t *state=&runtime->scan_observed;
    if(state->running==running && state->complete==complete && state->failed==failed &&
       state->cache_loaded==cache_loaded && state->cache_error==cache_error) return false;
    state->running=running; state->complete=complete; state->failed=failed;
    state->cache_loaded=cache_loaded; state->cache_error=cache_error;
    ++state->revision;
    return true;
}

app_scan_snapshot_t app_runtime_scan_snapshot(const app_runtime_t *runtime)
{ return runtime?runtime->scan_observed:(app_scan_snapshot_t){0}; }

app_scan_plan_t app_runtime_scan_plan(const app_runtime_t *runtime,app_scan_inputs_t input)
{
    if(!runtime || !runtime->resources) return (app_scan_plan_t){0};
    bool awake=runtime->controls->power==CONTROL_AWAKE;
    bool requested=runtime->scan_rescan_requested;
    bool reset=requested && !input.scan_running && !input.player_owned &&
        !input.cache_writer_running && !input.cache_pending &&
        !resources_active(runtime->resources,SERVICE_SCAN);
    return (app_scan_plan_t){
        .cancel=runtime->scan_cancel_requested || requested || app_scan_cancel_needed(awake,input.browser_open,
            input.camera_pending,input.camera_busy,input.microphone_busy,
            input.player_lease_waiting),
        .reset=reset,
        .start=!runtime->scan_cancel_requested && !input.player_lease_waiting && (input.scan_enabled || reset) &&
            app_scan_start_ready(awake,
            requested && !reset,input.scan_running,
            input.scan_complete && !reset,input.scan_failed && !reset,
            input.browser_open,input.camera_pending,input.camera_busy,
            input.microphone_busy,input.player_owned,input.player_transitioning)
    };
}

void app_runtime_scan_finished(app_runtime_t *runtime,bool release_confirmed)
{
    if(!runtime || !runtime->resources || !runtime->scan_token) return;
    uint64_t token=runtime->scan_token;
    if(finish_lease(runtime->resources,SERVICE_SCAN,token,release_confirmed))
        runtime->scan_token=0;
}

uint64_t app_runtime_scan_token(const app_runtime_t *runtime)
{ return runtime?runtime->scan_token:0; }

static int capture_slot(resource_service_t service)
{
    return service==SERVICE_CAMERA?0:service==SERVICE_MICROPHONE?1:-1;
}

uint64_t app_runtime_capture_request(app_runtime_t *runtime,resource_service_t service,
                                     uint64_t generation)
{
    int slot=capture_slot(service);
    if(!runtime || !runtime->resources || slot<0 ||
       runtime->controls->power!=CONTROL_AWAKE) return 0;
    if(!generation) generation=1;
    if(runtime->capture_token[slot]) {
        if(resources_valid(runtime->resources,service,
            runtime->capture_generation[slot],runtime->capture_token[slot]))
            return runtime->capture_token[slot];
        if(resources_active(runtime->resources,service)) return 0;
        runtime->capture_token[slot]=0; /* A separately confirmed release. */
    }
    resource_mask_t mask=service==SERVICE_CAMERA?
        RESOURCE_CAMERA|RESOURCE_P4:
        RESOURCE_MICROPHONE|RESOURCE_AUDIO|RESOURCE_P4;
    resource_grant_t grant=resources_request(runtime->resources,service,generation,mask,true);
    runtime->capture_generation[slot]=generation;
    if(grant.result==RESOURCE_GRANTED)
        runtime->capture_token[slot]=grant.token;
    return runtime->capture_token[slot];
}

uint64_t app_runtime_capture_token(const app_runtime_t *runtime,resource_service_t service)
{
    int slot=capture_slot(service);
    return runtime && slot>=0?runtime->capture_token[slot]:0;
}

void app_runtime_capture_release(app_runtime_t *runtime,resource_service_t service,
                                 bool release_confirmed)
{
    int slot=capture_slot(service);
    if(!runtime || !runtime->resources || slot<0 || !runtime->capture_token[slot]) return;
    uint64_t token=runtime->capture_token[slot];
    if(finish_lease(runtime->resources,service,token,release_confirmed))
        runtime->capture_token[slot]=0;
}

void app_runtime_capture_cancel_pending(app_runtime_t *runtime,resource_service_t service)
{
    int slot=capture_slot(service);
    if(runtime && runtime->resources && slot>=0 && !runtime->capture_token[slot])
        resources_cancel_pending(runtime->resources,service,runtime->capture_generation[slot]);
}

static int writer_slot(resource_service_t service)
{ return service==SERVICE_CACHE?0:service==SERVICE_PREFERENCES?1:-1; }

uint64_t app_runtime_writer_request(app_runtime_t *runtime,resource_service_t service,
                                    uint64_t generation)
{
    int slot=writer_slot(service);
    if(!runtime || !runtime->resources || slot<0 || !generation) return 0;
    if(runtime->writer_token[slot]) {
        if(resources_valid(runtime->resources,service,
            runtime->writer_generation[slot],runtime->writer_token[slot]))
            return runtime->writer_token[slot];
        if(resources_active(runtime->resources,service)) return 0;
        runtime->writer_token[slot]=0; /* A separately confirmed release. */
    }
    resource_grant_t grant=resources_request(runtime->resources,service,generation,
        RESOURCE_P10,service==SERVICE_PREFERENCES);
    runtime->writer_generation[slot]=generation;
    if(grant.result==RESOURCE_GRANTED) runtime->writer_token[slot]=grant.token;
    return runtime->writer_token[slot];
}
uint64_t app_runtime_final_preferences_request(app_runtime_t *runtime,uint64_t generation)
{
    if(!runtime || !runtime->resources || runtime->writer_token[1]) return 0;
    resource_grant_t grant=resources_final_preferences(runtime->resources,generation);
    if(grant.result!=RESOURCE_GRANTED) return 0;
    runtime->writer_generation[1]=generation;
    runtime->writer_token[1]=grant.token;
    return grant.token;
}

void app_runtime_writer_finished(app_runtime_t *runtime,resource_service_t service,
                                 bool commit_confirmed)
{
    int slot=writer_slot(service);
    if(!runtime || !runtime->resources || slot<0 || !runtime->writer_token[slot]) return;
    uint64_t token=runtime->writer_token[slot];
    if(finish_lease(runtime->resources,service,token,commit_confirmed))
        runtime->writer_token[slot]=0;
}

void app_runtime_writer_cancel_pending(app_runtime_t *runtime,resource_service_t service)
{
    int slot=writer_slot(service);
    if(runtime && runtime->resources && slot>=0 && !runtime->writer_token[slot])
        resources_cancel_pending(runtime->resources,service,runtime->writer_generation[slot]);
}

app_save_state_t app_runtime_save_feedback(const app_runtime_t *runtime,
    bool writer_running,bool writer_blocked,bool running_matches_current,
    bool current_differs_from_committed,bool saved_once)
{
    bool storage_uncertain=runtime && runtime->resources &&
        (runtime->resources->slots[SERVICE_CACHE].state==LEASE_UNCERTAIN ||
         runtime->resources->slots[SERVICE_PREFERENCES].state==LEASE_UNCERTAIN);
    if(writer_blocked || storage_uncertain) return APP_SAVE_UNCONFIRMED;
    if(writer_running && running_matches_current) return APP_SAVE_RUNNING;
    if(current_differs_from_committed) return APP_SAVE_DIRTY;
    return saved_once?APP_SAVE_CONFIRMED:APP_SAVE_UNCHANGED;
}

bool app_runtime_storage_confirmed(const app_runtime_t *runtime,bool preferences_blocked)
{
    return runtime && runtime->resources && !preferences_blocked &&
        !resources_active(runtime->resources,SERVICE_CACHE) &&
        !resources_active(runtime->resources,SERVICE_PREFERENCES);
}

bool app_runtime_shutdown_confirmed(const app_runtime_t *runtime,
                                    app_cleanup_report_t report)
{
    if(!runtime || !runtime->resources || !runtime->controls || !runtime->player ||
       runtime->controls->power!=CONTROL_SHUTDOWN_PREVIEW ||
       !report.touch || !report.controls || !report.audio || !report.wifi ||
       !report.bluetooth || !report.storage || !report.backlight || !report.camera ||
       runtime->player->owned || runtime->player->queued ||
       runtime->player->status!=PLAYER_STOPPED) return false;
    for(unsigned i=0;i<SERVICE_COUNT;++i)
        if(resources_active(runtime->resources,(resource_service_t)i)) return false;
    return true;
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
