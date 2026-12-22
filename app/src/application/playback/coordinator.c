#include "src/application/playback/coordinator.h"
#include <string.h>

static void changed(app_coordinator_t *app)
{
    ++app->state.revision;
    app->state.pending_commands=app->command_count+app->tracked_depth;
    app->state.pending_events=app->event_count;
}

void app_coordinator_init(app_coordinator_t *app)
{
    memset(app,0,sizeof(*app));
    app->state.can_start=true;
    app->state.desired=APP_COMMAND_COUNT;
    app->priority_kind=APP_COMMAND_COUNT;
    app->state.preferences=APP_IDLE;
}

void app_coordinator_diagnostics(app_coordinator_t *app,radio_diagnostics_t *sink)
{ if(app) app->diagnostics=sink; }

app_submit_result_t app_submit(app_coordinator_t *app, app_command_kind_t kind,
                               int32_t value, unsigned item, uint64_t *id)
{
    if(!app || kind>=APP_COMMAND_COUNT) return APP_INVALID;
    if(kind==APP_STOP || kind==APP_CANCEL || kind==APP_SHUTDOWN) {
        if(app->state.shutdown) return APP_STOPPING;
        /* A consumed Stop/Cancel is still in flight until its release. */
        if(app->state.stopping && app->priority_kind==APP_COMMAND_COUNT &&
           app->state.observed!=APP_UNCERTAIN && app->state.observed!=APP_FAILED &&
           (kind==app->state.desired ||
            (kind==APP_CANCEL && app->state.desired==APP_STOP))) {
            if(id) *id=app->state.request_id;
            return APP_ACCEPTED;
        }
        /* A stronger priority supersedes an in-flight request. */
        if(app->state.stopping && app->priority_kind==APP_COMMAND_COUNT) {
            app->priority_generation=++app->state.generation;
            app->state.request_id=++app->next_id;
        }
        if(app->priority_kind==APP_COMMAND_COUNT || kind==APP_SHUTDOWN ||
           (kind==APP_STOP && app->priority_kind==APP_CANCEL))
            app->priority_kind=kind;
        if(!app->priority_generation) {
            app->priority_generation=++app->state.generation;
            app->state.request_id=++app->next_id;
        }
        app->state.desired=kind;
        app->state.observed=APP_PENDING;
        app->command_head=app->command_count=0;
        if(id) *id=app->state.request_id;
        app->state.stopping=true;
        app->state.can_start=false;
        radio_diag_record(app->diagnostics,(uint32_t)kind,RADIO_DIAG_ACCEPTED,APP_ACCEPTED,
                          app->state.request_id,app->state.generation);
        changed(app);
        return APP_ACCEPTED;
    }
    if(app->state.shutdown || app->state.stopping)
        return APP_STOPPING;
    /* Values replace unconsumed values of the same kind. The request ID is
     * preserved so an adapter can reject an obsolete completion. */
    if(kind==APP_VOLUME || kind==APP_BRIGHTNESS) {
        for(unsigned i=0;i<app->command_count;++i) {
            app_command_t *slot=&app->commands[(app->command_head+i)%APP_COMMAND_CAPACITY];
            if(slot->kind==kind) {
                slot->value=value;
                slot->item=item;
                if(id) *id=slot->id;
                changed(app);
                return APP_ACCEPTED;
            }
        }
    }
    if(app->command_count==APP_COMMAND_CAPACITY) return APP_BUSY;
    uint64_t generation=++app->state.generation;
    uint64_t request=++app->next_id;
    app->commands[(app->command_head+app->command_count)%APP_COMMAND_CAPACITY]=
        (app_command_t){.kind=kind,.id=request,.generation=generation,
            .value=value,.item=item};
    ++app->command_count;
    if(app->command_count>app->state.command_high_water)
        app->state.command_high_water=app->command_count;
    if(kind==APP_PREFERENCES) {
        app->state.preferences=APP_PENDING;
        app->state.preferences_id=request;
        app->state.preferences_generation=generation;
    }
    else {
        app->state.desired=kind;
        app->state.request_id=request;
        app->state.observed=APP_PENDING;
    }
    if(id) *id=request;
    radio_diag_record(app->diagnostics,(uint32_t)kind,RADIO_DIAG_ACCEPTED,APP_ACCEPTED,
                      request,generation);
    changed(app);
    return APP_ACCEPTED;
}

app_submit_result_t app_submit_text(app_coordinator_t *app,app_command_kind_t kind,
                                    const char *value,uint64_t *id)
{
    if(!app || kind!=APP_TIME_SET || !value) return APP_INVALID;
    size_t length=strlen(value);
    if(length>=sizeof(app->commands[0].text)) return APP_INVALID;
    app_submit_result_t result=app_submit(app,kind,0,0,id);
    if(result==APP_ACCEPTED) {
        app_command_t *slot=&app->commands[(app->command_head+app->command_count-1)%APP_COMMAND_CAPACITY];
        memcpy(slot->text,value,length+1);
    }
    return result;
}

bool app_track_request(app_coordinator_t *app,app_command_kind_t kind,uint64_t *id,uint64_t *generation)
{
    if(!app || !id || !generation || kind>=APP_COMMAND_COUNT || app->state.shutdown ||
       app->state.stopping) return false;
    *id=++app->next_id;
    *generation=++app->state.generation;
    app->state.desired=kind;
    app->state.request_id=*id;
    app->state.observed=APP_PENDING;
    radio_diag_record(app->diagnostics,(uint32_t)kind,RADIO_DIAG_ACCEPTED,APP_ACCEPTED,*id,*generation);
    changed(app);
    return true;
}

void app_track_depth(app_coordinator_t *app,unsigned pending)
{
    if(app->tracked_depth==pending) return;
    app->tracked_depth=pending;
    changed(app);
    if(app->state.pending_commands>app->state.command_high_water)
        app->state.command_high_water=app->state.pending_commands;
}

bool app_take_command(app_coordinator_t *app, app_command_t *command)
{
    if(!app || !command) return false;
    if(app->priority_kind!=APP_COMMAND_COUNT) {
        app_command_kind_t kind=app->priority_kind;
        app->priority_kind=APP_COMMAND_COUNT;
        *command=(app_command_t){.kind=kind,.id=app->state.request_id,
            .generation=app->priority_generation};
        app->priority_generation=0;
        if(kind==APP_SHUTDOWN) app->state.shutdown=true;
        changed(app);
        return true;
    }
    if(!app->command_count || app->state.shutdown) return false;
    *command=app->commands[app->command_head];
    app->command_head=(app->command_head+1)%APP_COMMAND_CAPACITY;
    --app->command_count;
    changed(app);
    return true;
}

bool app_post_event(app_coordinator_t *app, app_event_t event)
{
    if(!app || event.command>=APP_COMMAND_COUNT || event.kind>APP_EVENT_UNCERTAIN)
        return false;
    if(app->event_count==APP_EVENT_CAPACITY) return false;
    app->events[(app->event_head+app->event_count)%APP_EVENT_CAPACITY]=event;
    ++app->event_count;
    if(app->event_count>app->state.event_high_water)
        app->state.event_high_water=app->event_count;
    changed(app);
    return true;
}

void app_step(app_coordinator_t *app, uint64_t now_ms)
{
    (void)now_ms;
    if(!app) return;
    while(app->event_count) {
        app_event_t event=app->events[app->event_head];
        app->event_head=(app->event_head+1)%APP_EVENT_CAPACITY;
        --app->event_count;
        static const radio_diag_phase_t phases[]={RADIO_DIAG_STARTED,RADIO_DIAG_COMPLETED,
            RADIO_DIAG_FAILED,RADIO_DIAG_RELEASED,RADIO_DIAG_COMMITTED,RADIO_DIAG_UNCERTAIN};
        bool current=event.command==APP_PREFERENCES?
            event.id==app->state.preferences_id &&
            event.generation==app->state.preferences_generation:
            event.command==app->state.desired &&
            event.id==app->state.request_id &&
            event.generation==app->state.generation;
        radio_diag_record(app->diagnostics,(uint32_t)event.command,phases[event.kind],
                          current?0u:1u,event.id,event.generation);
        /* A late release is still evidence that the named lease was freed. */
        if(event.kind==APP_EVENT_RELEASED && event.lease_token)
            app->state.released_token=event.lease_token;
        if(event.command==APP_PREFERENCES) {
            if(event.id==app->state.preferences_id &&
               event.generation==app->state.preferences_generation)
                app->state.preferences=event.kind==APP_EVENT_COMMITTED?APP_IDLE:
                    event.kind==APP_EVENT_UNCERTAIN?APP_UNCERTAIN:
                    event.kind==APP_EVENT_FAILED?APP_FAILED:APP_RUNNING;
        } else if(event.command==app->state.desired &&
                  event.id==app->state.request_id &&
                  event.generation==app->state.generation) {
            switch(event.kind) {
            case APP_EVENT_STARTED: app->state.observed=APP_RUNNING; break;
            case APP_EVENT_OBSERVED: app->state.observed=APP_IDLE; break;
            case APP_EVENT_FAILED: app->state.observed=APP_FAILED; break;
            case APP_EVENT_UNCERTAIN: app->state.observed=APP_UNCERTAIN; break;
            case APP_EVENT_RELEASED:
                app->state.observed=APP_IDLE;
                if(event.command==APP_STOP || event.command==APP_CANCEL ||
                   event.command==APP_SHUTDOWN) {
                    app->state.stopping=false;
                    app->state.can_start=!app->state.shutdown;
                }
                break;
            case APP_EVENT_COMMITTED: app->state.observed=APP_IDLE; break;
            }
        }
        changed(app);
    }
}

app_snapshot_t app_snapshot(const app_coordinator_t *app)
{
    return app->state;
}

void app_observe_external(app_coordinator_t *app,app_external_kind_t kind,
                          app_snapshot_t observed)
{
    if(!app || kind>=APP_EXTERNAL_COUNT) return;
    app_external_state_t *slot=&app->state.external[kind];
    app_external_state_t next={.revision=observed.revision,
        .id=observed.request_id,.generation=observed.generation,
        .desired=observed.desired,.observed=observed.observed,
        .pending=observed.pending_commands!=0 || observed.pending_events!=0,
        .stopping=observed.stopping};
    if(slot->revision!=next.revision || slot->id!=next.id ||
       slot->generation!=next.generation || slot->desired!=next.desired ||
       slot->observed!=next.observed || slot->pending!=next.pending ||
       slot->stopping!=next.stopping) {
        *slot=next;
        changed(app);
    }
}

bool app_wake_ready(bool requested,bool player_owned,bool scan_running,
                    bool player_stopping,bool player_fault)
{
    return requested && !player_owned && !scan_running &&
        !player_stopping && !player_fault;
}

bool app_browser_safe(bool scan_owned,bool camera_owned,bool mic_owned,
                      bool camera_safe,bool mic_safe)
{
    return !scan_owned && !camera_owned && !mic_owned &&
        camera_safe && mic_safe;
}

bool app_capture_ready(bool player_owned,bool player_queued,bool player_stopping,
                       bool scan_running,bool other_capture_busy,bool other_safe)
{
    return !player_owned && !player_queued && !player_stopping &&
        !scan_running && !other_capture_busy && other_safe;
}

bool app_scan_cancel_needed(bool awake,bool browser_open,bool camera_pending,
                            bool camera_busy,bool microphone_busy,bool player_lease_waiting)
{
    return !awake || browser_open || camera_pending || camera_busy ||
        microphone_busy || player_lease_waiting;
}

bool app_scan_start_ready(bool awake,bool scan_requested,bool scan_running,
                          bool scan_complete,bool scan_failed,bool browser_open,
                          bool camera_pending,bool camera_busy,bool microphone_busy,
                          bool player_owned,bool player_transitioning)
{
    return awake && !scan_requested && !scan_running && !scan_complete &&
        !scan_failed && !browser_open && !camera_pending && !camera_busy &&
        !microphone_busy && !player_owned && !player_transitioning;
}

bool app_network_stop_needed(bool awake,bool player_owned,bool cellular_running,
                             bool cellular_owned,bool cellular_fault)
{
    return !awake && !player_owned && (cellular_running || cellular_owned) &&
        !cellular_fault;
}

bool app_cd_refresh_due(bool cd_visible,bool cd_absent,uint32_t now_ms,
                        uint32_t previous_ms)
{
    return cd_visible && cd_absent && (uint32_t)(now_ms-previous_ms)>=3000;
}

bool app_preferences_due(bool changed,bool writer_running,bool writer_blocked,
                         bool cache_pending,uint32_t now_ms,uint32_t changed_at_ms)
{
    return changed && !writer_running && !writer_blocked && !cache_pending &&
        (uint32_t)(now_ms-changed_at_ms)>=2000;
}

bool app_browser_audio_request(bool enabled,bool close_requested,bool requested,
                               bool resources_safe,bool player_stopped,
                               bool player_owned,bool player_queued)
{
    return enabled && !close_requested && !requested && resources_safe &&
        player_stopped && !player_owned && !player_queued;
}

bool app_browser_audio_ready(bool enabled,bool browser_owned,bool player_playing,
                             bool player_stopped,bool player_owned,bool player_queued)
{
    return enabled?(browser_owned && player_playing && player_owned):
        (player_stopped && !player_owned && !player_queued);
}

bool app_browser_audio_stop(bool enabled,bool requested,bool browser_owned,
                            bool player_error,bool player_stopped,bool player_stopping)
{
    return enabled && requested &&
        (!browser_owned || player_error || player_stopped || player_stopping);
}
