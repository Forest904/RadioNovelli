#include "src/application/runtime/internal.h"
#include "src/core/audio/presets.h"

bool runtime_finish_lease(resource_arbiter_t *resources,resource_service_t service,
                         uint64_t token,bool confirmed)
{
    if(!resources_release_request(resources,service,token)) return false;
    return confirmed?resources_release_confirm(resources,service,token):
        resources_uncertain(resources,service,token);
}

/* The application step is the sole consumer of this coordinator. Make room
 * for a terminal event before publishing it; losing a release would leave
 * Stop pending even though the player has already relinquished its lease. */
void runtime_publish(app_runtime_t *runtime,app_event_t event,uint32_t now_ms)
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
    runtime_video_init(runtime);
    runtime->player=player;
    runtime->controls=controls;
    runtime->resources=resources;
    runtime->system=system_snapshot_initial();
    runtime->captures[0].safe=runtime->captures[1].safe=true;
    runtime->preferences=(radio_preferences_t){.brightness=80,.timeout_seconds=60,
        .last_fm_khz=98700,.music_tab=RADIO_CD};

}

bool app_runtime_feature_available(const app_runtime_t *r,app_feature_t feature)
{
    switch(feature) {
    case APP_FEATURE_CELLULAR: return r->ports.cellular.request!=NULL;
    case APP_FEATURE_DIRECTORY: return r->ports.directory_request!=NULL;
    case APP_FEATURE_DIRECTORY_PLAY: return r->ports.directory_play!=NULL;
    case APP_FEATURE_SUPPORT: return r->ports.support_enable!=NULL;
    case APP_FEATURE_UPDATE: return r->ports.update_request!=NULL;
    case APP_FEATURE_MUSIC: return r->ports.music_request!=NULL;
    }
    return false;
}
bool app_runtime_wifi_intent(app_runtime_t *r,wifi_action_t action,const wifi_network_t *network,const char *value)
{ return app_runtime_wifi(r,r->ports.wifi,action,network,value); }
bool app_runtime_cellular_intent(app_runtime_t *r,cellular_action_t action,const char *value)
{ return app_runtime_cellular(r,r->ports.cellular,action,value); }
bool app_runtime_cellular_switch(app_runtime_t *r,cellular_action_t action,uint32_t now)
{ return app_runtime_cellular_after_stop(r,r->ports.cellular,action,now); }
void app_runtime_jack(app_runtime_t *r,bool enabled)
{ if(r->ports.jack_change) r->ports.jack_change(enabled); }
void app_runtime_equalizer(app_runtime_t *r,eq_preferences_t eq)
{
    r->eq_compare=false;
    r->preferences.eq=eq;
    if(r->ports.eq_change) r->ports.eq_change(eq);
}
bool app_runtime_factory(app_runtime_t *r,unsigned id)
{
    const eq_factory_t *preset=eq_factory(id);
    if(!preset) return false;
    eq_preferences_t eq=r->preferences.eq;
    for(unsigned i=0;i<EQ_OUTPUT_COUNT;i++) eq.curve[i]=preset->curve;
    app_runtime_equalizer(r,eq);
    return true;
}
void app_runtime_compare(app_runtime_t *r,bool enabled)
{
    if(r->eq_compare==enabled) return;
    r->eq_compare=enabled;
    eq_preferences_t live=r->preferences.eq;
    if(enabled) memset(live.curve,0,sizeof(live.curve));
    if(r->ports.eq_change) r->ports.eq_change(live);
}
bool app_runtime_comparing(const app_runtime_t *r) { return r->eq_compare; }
eq_state_t app_runtime_eq_state(const app_runtime_t *r)
{ return r->ports.eq_state?r->ports.eq_state():EQ_WAITING; }
void app_runtime_display(app_runtime_t *r,unsigned brightness,unsigned timeout)
{
    r->preferences.brightness=brightness; r->preferences.timeout_seconds=timeout;
    if(r->ports.display_change) r->ports.display_change(r->ports.display_context,brightness,timeout);
}
void app_runtime_support(app_runtime_t *r,bool enabled)
{ if(r->ports.support_enable) r->ports.support_enable(r->ports.connected_context,enabled); }
bool app_runtime_update(app_runtime_t *r,update_action_t action,const char *version)
{ return r->ports.update_request && r->ports.update_request(r->ports.connected_context,action,version); }
bool app_runtime_recognize(app_runtime_t *r)
{
    return r->ports.music_request && r->player->status==PLAYER_PLAYING &&
        r->ports.music_request(r->ports.connected_context,r->player->source);
}
bool app_runtime_directory(app_runtime_t *r,const web_directory_query_t *query)
{ return r->ports.directory_request && r->ports.directory_request(r->ports.connected_context,query); }
bool app_runtime_directory_play(app_runtime_t *r,const web_directory_station_t *station,
                                uint32_t now,app_play_guard_t guard)
{
    if(!r->ports.directory_play || !station || r->player->owned || r->player->queued ||
       r->player->status!=PLAYER_STOPPED || r->controls->power!=CONTROL_AWAKE ||
       r->stop_pending || guard.web_network_busy || !app_snapshot(&r->coordinator).can_start ||
       resources_active(r->resources,SERVICE_CAMERA) ||
       resources_active(r->resources,SERVICE_MICROPHONE)) return false;
    r->ports.directory_play(r->ports.directory_audio,station);
    return app_runtime_play(r,RADIO_WEB,WEB_DIRECTORY_ITEM,now,guard);
}
const uint8_t *app_runtime_station_art(app_runtime_t *r,const char *id,const fm_rds_t *rds,
                                      size_t *bytes,unsigned *width,unsigned *height)
{
    return r->ports.station_art?r->ports.station_art(r->ports.art_context,id,rds,bytes,width,height):NULL;
}
bool app_runtime_web_select(app_runtime_t *r,bool roma,unsigned index)
{ return r->ports.web && r->ports.web_select && r->ports.web_select(r->ports.web,roma,index); }
bool app_runtime_web_select_index(app_runtime_t *r,unsigned index)
{
    if(!r->ports.web || index>=r->ports.web->count) return false;
    r->ports.web->selected=index; r->ports.web->has_selection=true;
    return true;
}

app_player_snapshot_t app_runtime_player_snapshot(const app_runtime_t *runtime)
{
    const player_t *p=runtime->player;
    return (app_player_snapshot_t){.status=p->status,.source=p->source,.item=p->item,
        .fm_frequency=p->fm_frequency,.revision=p->revision,.request=p->request,
        .owned=p->owned,.queued=p->queued,.error=p->error,.progress=p->progress};
}
controls_t app_runtime_controls_snapshot(const app_runtime_t *runtime)
{ return *runtime->controls; }

void app_runtime_step(app_runtime_t *runtime, uint32_t now_ms)
{
    if(runtime->time.snapshot)
        runtime->time.observed=runtime->time.snapshot(runtime->time.context);
    for(unsigned i=0;i<APP_TRANSPORT_KIND_COUNT;++i) {
        if(!runtime->cancellation_pending[i]) continue;
        app_transport_t intent=runtime->cancellations[i];
        memset(&runtime->cancellations[i],0,sizeof(intent));
        runtime->cancellation_pending[i]=false;
        runtime_dispatch_intent(runtime,intent,now_ms);
    }
    for(unsigned budget=0;runtime->transport_count && budget<8 && !runtime->stop_pending;++budget) {
        app_transport_t intent=runtime->transports[runtime->transport_head];
        memset(&runtime->transports[runtime->transport_head],0,sizeof(intent));
        runtime->transport_head=(runtime->transport_head+1)%APP_TRANSPORT_CAPACITY;
        --runtime->transport_count;
        runtime_dispatch_intent(runtime,intent,now_ms);
    }
    app_track_depth(&runtime->coordinator,runtime->transport_count);
    if(runtime->controls->power==CONTROL_AWAKE)
        resources_resume(runtime->resources);
    else if(!runtime->resources->suspended)
        resources_suspend(runtime->resources);
    player_poll(runtime->player,now_ms);
    if(runtime->stop_pending && runtime->player->status==PLAYER_STOPPED &&
       !runtime->player->owned && !runtime->player->queued) {
        runtime_publish(runtime,(app_event_t){APP_EVENT_RELEASED,
            APP_STOP,runtime->stop_id,runtime->stop_generation,0},now_ms);
        runtime->stop_pending=false;
    }
    if(runtime->after_stop_pending && !runtime->stop_pending &&
       runtime->controls->power==CONTROL_AWAKE) {
        if(runtime_post(runtime,runtime->after_stop)) runtime->after_stop_pending=false;
    }
    for(unsigned i=0;i<APP_EXTERNAL_COUNT;++i)
        if(runtime->external[i].observe)
            app_observe_external(&runtime->coordinator,(app_external_kind_t)i,
                runtime->external[i].observe(runtime->external[i].context,now_ms));
    controls_tick(runtime->controls,now_ms);
    runtime_media_step(runtime,now_ms);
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
        app_runtime_compare(runtime,false);
        runtime->media.cd_insertion_armed=false;
        app_runtime_capture_cancel(runtime,SERVICE_CAMERA);
        app_runtime_capture_cancel(runtime,SERVICE_MICROPHONE);
        runtime->scan_rescan_requested=false;
        runtime->scan_cancel_requested=true;
        for(unsigned i=0;i<runtime->transport_count;++i)
            runtime_observe_dispatch(runtime,&runtime->transports[(runtime->transport_head+i)%APP_TRANSPORT_CAPACITY],
                APP_DISPATCH_CANCELLED);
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
                runtime_publish(runtime,(app_event_t){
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
        !(runtime->browser_flow.youtube && (runtime->browser_flow.waiting || runtime->browser_flow.visible)) &&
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
    if(runtime_finish_lease(runtime->resources,service,token,commit_confirmed))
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
    bool accepted=runtime->time.submit(runtime->time.context,kind,value,text);
    if(accepted && kind==APP_TIME_ZONE) runtime->preferences.timezone=value;
    return accepted;
}

time_status_t app_runtime_time_snapshot(const app_runtime_t *runtime)
{ return runtime?runtime->time.observed:(time_status_t){0}; }
bool app_runtime_time_available(const app_runtime_t *runtime)
{ return runtime && runtime->time.submit && runtime->time.snapshot; }

app_dab_status_t app_runtime_dab_status(const app_runtime_t *r)
{
    return (app_dab_status_t){r->dab_revision,r->scan_mode,r->dab_verified,r->dab_cache_error};
}
system_snapshot_t app_runtime_system_status(const app_runtime_t *r) { return r->system; }
bool app_runtime_browser_audio_requested(const app_runtime_t *r) { return r->browser_audio_requested; }
bool app_runtime_browser_bound(const app_runtime_t *r) { return r->browser!=NULL; }
