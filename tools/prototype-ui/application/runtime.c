#include "application/runtime.h"
#include "camera/camera.h"
#include <stdio.h>
#include <string.h>

static int capture_slot(resource_service_t service);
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
    runtime->captures[0].safe=runtime->captures[1].safe=true;
    runtime->preferences=(radio_preferences_t){.brightness=80,.timeout_seconds=60,
        .last_fm_khz=98700,.music_tab=RADIO_CD};

}

static app_command_kind_t intent_kind(const app_transport_t *intent);

static bool dispatch(const app_transport_t *intent)
{
    switch(intent->kind) {
    case APP_TRANSPORT_MEDIA:
        return intent->dispatch.media(intent->context,(cd_command_t)intent->action);
    case APP_TRANSPORT_SCAN: case APP_TRANSPORT_CANCEL:
        intent->dispatch.signal(intent->context); return true;
    case APP_TRANSPORT_BLUETOOTH:
        return intent->dispatch.bluetooth(intent->context,(bt_action_t)intent->action,intent->path);
    case APP_TRANSPORT_WIFI:
        return intent->dispatch.wifi(intent->context,(wifi_action_t)intent->action,
            intent->has_network?&intent->network:NULL,intent->has_text?intent->text:NULL);
    case APP_TRANSPORT_CELLULAR:
        return intent->dispatch.cellular(intent->context,(cellular_action_t)intent->action,
            intent->has_text?intent->text:NULL);
    case APP_TRANSPORT_CAMERA:
        return intent->dispatch.camera(intent->context,intent->action,intent->item);
    case APP_TRANSPORT_MICROPHONE:
        return intent->dispatch.microphone(intent->context);
    default: return false;
    }
}

static void observe_dispatch(app_runtime_t *runtime,const app_transport_t *intent,
                             app_dispatch_state_t state)
{
    app_dispatch_snapshot_t *current=&runtime->dispatch_observed[intent->kind];
    if(current->id==intent->id && current->generation==intent->generation)
        current->state=state;
}

app_dispatch_snapshot_t app_runtime_dispatch_snapshot(const app_runtime_t *runtime,app_transport_kind_t kind)
{
    return runtime && kind<APP_TRANSPORT_KIND_COUNT?runtime->dispatch_observed[kind]:
        (app_dispatch_snapshot_t){0};
}

static void dispatch_intent(app_runtime_t *runtime,app_transport_t intent,uint32_t now_ms)
{
    app_command_kind_t kind=intent_kind(&intent);
    publish(runtime,(app_event_t){APP_EVENT_STARTED,kind,intent.id,intent.generation,0},now_ms);
    bool accepted=dispatch(&intent);
    observe_dispatch(runtime,&intent,accepted?APP_DISPATCH_ACCEPTED:APP_DISPATCH_REJECTED);
    /* Acceptance only records transport delivery. Ownership and release are
     * reported separately by the corresponding worker/lease observer. */
    publish(runtime,(app_event_t){accepted?APP_EVENT_OBSERVED:APP_EVENT_FAILED,
        kind,intent.id,intent.generation,0},now_ms);
    memset(&intent,0,sizeof(intent));
}

void app_runtime_preferences_restore(app_runtime_t *r,radio_preferences_t preferences)
{ r->preferences=preferences; }
radio_preferences_t app_runtime_preferences_snapshot(const app_runtime_t *r)
{
    radio_preferences_t snapshot=r->preferences;
    snapshot.volume=r->controls->volume;
    return snapshot;
}
void app_runtime_preferences_navigation(app_runtime_t *r,unsigned page,unsigned radio_tab,
                                       unsigned music_tab,unsigned focus_fm,unsigned frequency)
{
    r->preferences.page=page;
    r->preferences.radio_tab=radio_tab;
    r->preferences.music_tab=music_tab;
    r->preferences.focus_fm=focus_fm;
    r->preferences.last_fm_khz=frequency;
}
personal_t app_runtime_personal_snapshot(const app_runtime_t *r)
{ return r->personal; }
static bool personal_editable(const app_runtime_t *r,personal_record_t kind)
{
    return !r->personal.busy && r->personal.status[kind]!=PERSONAL_READONLY &&
        r->personal.status[kind]!=PERSONAL_FAILED;
}
static void personal_edited(app_runtime_t *r,personal_record_t kind)
{
    r->personal.status[kind]=r->personal_persistent?PERSONAL_PENDING:PERSONAL_SAVED;
    r->personal.busy=r->personal_persistent;
}
personal_add_t app_runtime_favorite_add(app_runtime_t *r,radio_source_t source,const favorite_t *entry)
{
    if(source>RADIO_WEB || !personal_editable(r,PERSONAL_FAVORITES)) return PERSONAL_INVALID;
    personal_add_t result=favorite_add(&r->personal.favorites[source],source,entry);
    if(result==PERSONAL_ADDED) personal_edited(r,PERSONAL_FAVORITES);
    return result;
}
bool app_runtime_favorite_move(app_runtime_t *r,radio_source_t source,unsigned index,int direction)
{
    if(source>RADIO_WEB || !personal_editable(r,PERSONAL_FAVORITES) ||
       !favorite_move(&r->personal.favorites[source],index,direction)) return false;
    personal_edited(r,PERSONAL_FAVORITES); return true;
}
bool app_runtime_favorite_remove(app_runtime_t *r,radio_source_t source,unsigned index)
{
    if(source>RADIO_WEB || !personal_editable(r,PERSONAL_FAVORITES) ||
       !favorite_remove(&r->personal.favorites[source],index)) return false;
    personal_edited(r,PERSONAL_FAVORITES); return true;
}
personal_add_t app_runtime_preset_add(app_runtime_t *r,const eq_preset_t *preset)
{
    if(!personal_editable(r,PERSONAL_PRESETS)) return PERSONAL_INVALID;
    personal_add_t result=eq_preset_add(&r->personal.presets,preset);
    if(result==PERSONAL_ADDED) personal_edited(r,PERSONAL_PRESETS);
    return result;
}
bool app_runtime_preset_replace(app_runtime_t *r,unsigned index)
{
    if(!personal_editable(r,PERSONAL_PRESETS) || index>=r->personal.presets.count) return false;
    memcpy(r->personal.presets.entries[index].curve,r->preferences.eq.curve,sizeof(r->preferences.eq.curve));
    personal_edited(r,PERSONAL_PRESETS); return true;
}
bool app_runtime_preset_remove(app_runtime_t *r,unsigned index)
{
    if(!personal_editable(r,PERSONAL_PRESETS) || !eq_preset_remove(&r->personal.presets,index)) return false;
    personal_edited(r,PERSONAL_PRESETS); return true;
}
bool app_runtime_preset_apply(app_runtime_t *r,unsigned index)
{
    if(index>=r->personal.presets.count) return false;
    eq_preferences_t eq=r->preferences.eq;
    eq_preset_apply(&eq,&r->personal.presets.entries[index]);
    app_runtime_equalizer(r,eq); return true;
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
{ r->preferences.eq=eq; if(r->ports.eq_change) r->ports.eq_change(eq); }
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

void app_runtime_bind_cd(app_runtime_t *runtime,app_cd_port_t port,bool automatic_probe)
{
    runtime->media.cd=port;
    runtime->media.cd_auto_probe=automatic_probe;
}
void app_runtime_bind_sd(app_runtime_t *runtime,app_sd_port_t port)
{ runtime->media.sd=port; }
bool app_runtime_media_available(const app_runtime_t *runtime,radio_source_t source)
{ return source==RADIO_CD?runtime->media.cd.command!=NULL:runtime->media.sd.command!=NULL; }
bool app_runtime_media_command(app_runtime_t *runtime,radio_source_t source,cd_command_t command,uint32_t now)
{
    if(source==RADIO_CD) {
        app_cd_port_t port=runtime->media.cd;
        if(command==CD_CMD_EJECT && runtime->player->source==RADIO_CD)
            return app_runtime_media_after_stop(runtime,port.context,port.command,command,now);
        return app_runtime_media(runtime,port.context,port.command,command);
    }
    app_sd_port_t port=runtime->media.sd;
    return app_runtime_media(runtime,port.context,port.command,command);
}
void app_runtime_cd_visible(app_runtime_t *runtime,bool visible)
{
    runtime->media.cd_visible=visible;
}
bool app_runtime_sd_scan(app_runtime_t *runtime,bool cancel)
{
    app_sd_port_t port=runtime->media.sd;
    return app_runtime_signal(runtime,port.context,cancel?port.cancel:port.scan,cancel);
}
cd_snapshot_t app_runtime_cd_snapshot(const app_runtime_t *runtime)
{ return runtime->media.cd_state; }
sd_snapshot_t app_runtime_sd_snapshot(const app_runtime_t *runtime)
{ return runtime->media.sd_state; }
sd_play_snapshot_t app_runtime_sd_play_snapshot(const app_runtime_t *runtime)
{ return runtime->media.sd_play; }
void app_runtime_sd_request_page(app_runtime_t *runtime,unsigned first)
{
    if(!runtime->media.sd_page.valid || runtime->media.sd_page.first!=first) {
        runtime->media.sd_page_requested=true;
        runtime->media.sd_first=first;
    }
}
bool app_runtime_sd_page(const app_runtime_t *runtime,unsigned first,app_sd_page_t *page)
{
    if(!runtime->media.sd_page.valid || runtime->media.sd_page.first!=first ||
       runtime->media.sd_page.catalog.revision!=runtime->media.sd_state.revision) return false;
    *page=runtime->media.sd_page;
    return true;
}
static void media_step(app_runtime_t *runtime,uint32_t now)
{
    app_cd_port_t cd=runtime->media.cd;
    app_sd_port_t sd=runtime->media.sd;
    bool watching=runtime->media.cd_visible && runtime->controls->power==CONTROL_AWAKE;
    if(!watching || !runtime->media.cd_watching) runtime->media.cd_insertion_armed=false;
    if(cd.snapshot || cd.snapshot_try) {
        cd_snapshot_t next=runtime->media.cd_state;
        if(cd.snapshot_try) (void)cd.snapshot_try(cd.context,&next);
        else next=cd.snapshot(cd.context);
        if(next.revision!=runtime->media.cd_state.revision) {
            runtime->media.cd_state=next;
            if(watching && next.state==CD_ABSENT) runtime->media.cd_insertion_armed=true;
            if(watching && ((next.state==CD_READY && next.count) || next.state==CD_DVD_READY) &&
               runtime->media.cd_insertion_armed) {
                runtime->media.cd_insertion_armed=false;
                (void)app_runtime_play(runtime,RADIO_CD,next.state==CD_DVD_READY?
                    cd_dvd_request(next.disc_generation,next.dvd_title):0,now,(app_play_guard_t){0});
            }
        }
        bool absent=next.state==CD_ABSENT || next.state==CD_WAITING;
        if(runtime->media.cd_auto_probe && app_cd_refresh_due(watching,
           absent || next.state==CD_DVD_READY || next.state==CD_READY ||
           next.state==CD_ERROR || next.state==CD_DVD_RUNTIME_ERROR ||
           next.state==CD_DVD_READ_ERROR,now,runtime->media.cd_probe_at)) {
            if(app_runtime_media_command(runtime,RADIO_CD,absent?CD_CMD_REFRESH:CD_CMD_CHECK_DISC,now))
                runtime->media.cd_probe_at=now;
        }
    }
    runtime->media.cd_watching=watching;
    if(sd.catalog_snapshot && now-runtime->media.sd_observed_at>=250) {
        (void)sd.catalog_snapshot(sd.catalog_context,&runtime->media.sd_state);
        if(sd.snapshot_try) (void)sd.snapshot_try(sd.context,&runtime->media.sd_play);
        else if(sd.snapshot) runtime->media.sd_play=sd.snapshot(sd.context);
        runtime->media.sd_observed_at=now;
        if(runtime->media.sd_page.valid &&
           runtime->media.sd_page.catalog.revision!=runtime->media.sd_state.revision)
            runtime->media.sd_page_requested=true;
    }
    if(sd.catalog_page && runtime->media.sd_page_requested) {
        app_sd_page_t next={.first=runtime->media.sd_first};
        if(sd.catalog_page(sd.catalog_context,next.first,&next.catalog,next.items,APP_SD_PAGE_SIZE)) {
            next.valid=true; runtime->media.sd_page=next;
            runtime->media.sd_state=next.catalog;
            runtime->media.sd_page_requested=false;
        }
    }
}

void app_runtime_step(app_runtime_t *runtime, uint32_t now_ms)
{
    if(runtime->time.snapshot)
        runtime->time.observed=runtime->time.snapshot(runtime->time.context);
    for(unsigned i=0;i<APP_TRANSPORT_KIND_COUNT;++i) {
        if(!runtime->cancellation_pending[i]) continue;
        app_transport_t intent=runtime->cancellations[i];
        memset(&runtime->cancellations[i],0,sizeof(intent));
        runtime->cancellation_pending[i]=false;
        dispatch_intent(runtime,intent,now_ms);
    }
    for(unsigned budget=0;runtime->transport_count && budget<8 && !runtime->stop_pending;++budget) {
        app_transport_t intent=runtime->transports[runtime->transport_head];
        memset(&runtime->transports[runtime->transport_head],0,sizeof(intent));
        runtime->transport_head=(runtime->transport_head+1)%APP_TRANSPORT_CAPACITY;
        --runtime->transport_count;
        dispatch_intent(runtime,intent,now_ms);
    }
    app_track_depth(&runtime->coordinator,runtime->transport_count);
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
    media_step(runtime,now_ms);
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
        runtime->media.cd_insertion_armed=false;
        app_runtime_capture_cancel(runtime,SERVICE_CAMERA);
        app_runtime_capture_cancel(runtime,SERVICE_MICROPHONE);
        runtime->scan_rescan_requested=false;
        runtime->scan_cancel_requested=true;
        for(unsigned i=0;i<runtime->transport_count;++i)
            observe_dispatch(runtime,&runtime->transports[(runtime->transport_head+i)%APP_TRANSPORT_CAPACITY],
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
    if(intent->kind==APP_TRANSPORT_CANCEL || intent->kind==APP_TRANSPORT_SCAN) return APP_SCAN;
    if(intent->kind==APP_TRANSPORT_BLUETOOTH) return APP_BLUETOOTH;
    if(intent->kind==APP_TRANSPORT_CAMERA) return APP_CAMERA;
    if(intent->kind==APP_TRANSPORT_MICROPHONE) return APP_MICROPHONE;
    if(intent->kind==APP_TRANSPORT_WIFI || intent->kind==APP_TRANSPORT_CELLULAR)
        return APP_NETWORK;
    return APP_MEDIA;
}

static bool post(app_runtime_t *runtime,app_transport_t intent)
{
    if(!runtime || runtime->controls->power!=CONTROL_AWAKE ||
       runtime->transport_count==APP_TRANSPORT_CAPACITY) return false;
    if(!app_track_request(&runtime->coordinator,intent_kind(&intent),&intent.id,&intent.generation))
        return false;
    runtime->dispatch_observed[intent.kind]=(app_dispatch_snapshot_t){
        intent.id,intent.generation,APP_DISPATCH_PENDING};
    runtime->transports[(runtime->transport_head+runtime->transport_count)%APP_TRANSPORT_CAPACITY]=intent;
    ++runtime->transport_count;
    if(runtime->transport_count>runtime->transport_high_water)
        runtime->transport_high_water=runtime->transport_count;
    app_track_depth(&runtime->coordinator,runtime->transport_count);
    return true;
}

static bool cancels_queued(const app_transport_t *cancel,const app_transport_t *queued)
{
    if(cancel->kind==APP_TRANSPORT_CANCEL)
        return queued->kind==APP_TRANSPORT_SCAN && cancel->context==queued->context;
    if(cancel->kind==APP_TRANSPORT_CELLULAR)
        return queued->kind==APP_TRANSPORT_CELLULAR || queued->kind==APP_TRANSPORT_WIFI;
    return cancel->kind==queued->kind;
}

static bool post_cancel(app_runtime_t *runtime,app_transport_t intent)
{
    if(!runtime || runtime->coordinator.state.shutdown) return false;
    unsigned kept=0;
    for(unsigned i=0;i<runtime->transport_count;++i) {
        unsigned index=(runtime->transport_head+i)%APP_TRANSPORT_CAPACITY;
        app_transport_t *queued=&runtime->transports[index];
        if(cancels_queued(&intent,queued)) observe_dispatch(runtime,queued,APP_DISPATCH_CANCELLED);
        else runtime->transports[(runtime->transport_head+kept++)%APP_TRANSPORT_CAPACITY]=*queued;
    }
    for(unsigned i=kept;i<runtime->transport_count;++i)
        memset(&runtime->transports[(runtime->transport_head+i)%APP_TRANSPORT_CAPACITY],0,sizeof(intent));
    runtime->transport_count=kept;
    app_track_depth(&runtime->coordinator,kept);
    if(runtime->stop_pending) return dispatch(&intent);
    unsigned slot=intent.kind;
    if(runtime->cancellation_pending[slot]) {
        app_transport_t *old=&runtime->cancellations[slot];
        if(old->context==intent.context && old->action==intent.action) return true;
        /* Latest cancellation for the same service supersedes its pending
         * request, never one for another service. */
        observe_dispatch(runtime,old,APP_DISPATCH_CANCELLED);
    }
    if(!app_track_request(&runtime->coordinator,intent_kind(&intent),&intent.id,&intent.generation))
        return false;
    runtime->dispatch_observed[slot]=(app_dispatch_snapshot_t){
        intent.id,intent.generation,APP_DISPATCH_PENDING};
    runtime->cancellations[slot]=intent;
    runtime->cancellation_pending[slot]=true;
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
    app_transport_t intent={.kind=cancel?APP_TRANSPORT_CANCEL:APP_TRANSPORT_SCAN,
        .context=context,.dispatch.signal=command};
    return cancel?post_cancel(runtime,intent):post(runtime,intent);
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
    app_transport_t intent={.kind=APP_TRANSPORT_CELLULAR,.context=port.context,
        .dispatch.cellular=port.request,.action=(unsigned)action,.has_text=value!=NULL};
    if(value) strcpy(intent.text,value);
    bool accepted=(action==CELL_CANCEL || action==CELL_DISABLE)?
        post_cancel(runtime,intent):post(runtime,intent);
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

void app_runtime_capture_visibility(app_runtime_t *r,resource_service_t service,bool visible)
{
    int slot=capture_slot(service);
    if(slot>=0) r->captures[slot].visible=visible;
}
app_capture_status_t app_runtime_capture_status(const app_runtime_t *r,resource_service_t service)
{
    int slot=capture_slot(service);
    return slot>=0?r->captures[slot]:(app_capture_status_t){0};
}
void app_runtime_capture_observed(app_runtime_t *r,resource_service_t service,bool available,bool busy,bool safe,bool preview)
{
    int slot=capture_slot(service);
    if(slot<0) return;
    app_capture_status_t *status=&r->captures[slot];
    status->available=available; status->busy=busy; status->safe=safe; status->preview=preview;
}
void app_runtime_capture_notice(app_runtime_t *r,resource_service_t service,const char *notice)
{
    int slot=capture_slot(service);
    if(slot>=0) snprintf(r->captures[slot].notice,sizeof(r->captures[slot].notice),"%s",notice?notice:"");
}
void app_runtime_capture_defer_power(app_runtime_t *r,resource_service_t service,input_action_t action)
{
    int slot=capture_slot(service);
    if(slot>=0) r->captures[slot].deferred_power=(unsigned)action+1;
}
bool app_runtime_capture_take_power(app_runtime_t *r,resource_service_t service,input_action_t *action)
{
    int slot=capture_slot(service);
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
    int slot=capture_slot(service);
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
    int slot=capture_slot(service);
    return runtime && slot>=0?runtime->capture_transition[slot]:(app_capture_transition_t){0};
}

void app_runtime_capture_cancel(app_runtime_t *runtime,resource_service_t service)
{
    int slot=capture_slot(service);
    if(!runtime || slot<0 || !runtime->capture_transition[slot].operation) return;
    runtime->capture_transition[slot].operation=0;
    app_runtime_capture_cancel_pending(runtime,service);
}

void app_runtime_capture_complete(app_runtime_t *runtime,resource_service_t service,uint64_t generation)
{
    int slot=capture_slot(service);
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
        post_cancel(runtime,intent):post(runtime,intent);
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
    app_runtime_capture_cancel(runtime,SERVICE_MICROPHONE);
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
