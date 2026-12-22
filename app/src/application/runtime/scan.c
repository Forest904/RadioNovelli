#include "src/application/runtime/internal.h"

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
    if(runtime_finish_lease(runtime->resources,SERVICE_SCAN,token,release_confirmed))
        runtime->scan_token=0;
}

uint64_t app_runtime_scan_token(const app_runtime_t *runtime)
{ return runtime?runtime->scan_token:0; }
