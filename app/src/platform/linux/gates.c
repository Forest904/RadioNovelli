#include "src/platform/linux/internal.h"

bool linux_cd_view_command(void *context,cd_command_t command)
{ return cd_audio_command(context,command); }
cd_snapshot_t linux_cd_view_snapshot(void *context)
{ return cd_audio_snapshot(context); }
bool linux_cd_view_snapshot_try(void *context,cd_snapshot_t *snapshot)
{ return cd_audio_snapshot_try(context,snapshot); }
static bool sd_view_command(void *context,cd_command_t command) { return sd_audio_command(context,command); }
static sd_play_snapshot_t sd_view_snapshot(void *context) { return sd_audio_snapshot(context); }

static void sd_gate_start(sd_gate_t *gate)
{
    if(!gate->token) {
        resource_grant_t grant=resources_request(gate->resources,SERVICE_SD,
            gate->generation,RESOURCE_SD,true);
        if(grant.result!=RESOURCE_GRANTED) return;
        gate->token=grant.token;
    }
    sd_snapshot_t state;
    if(!sd_catalog_snapshot_try(gate->catalog,&state)) return;
    gate->pending=false;
    gate->start_revision=state.revision;
    sd_catalog_scan(gate->catalog);
}
void linux_sd_gate_scan(void *context)
{
    sd_gate_t *gate=context;
    if(gate->token || gate->pending) return;
    ++gate->generation;
    if(!gate->generation) ++gate->generation;
    gate->pending=true;
    sd_gate_start(gate);
}
void linux_sd_gate_cancel(void *context)
{
    sd_gate_t *gate=context;
    if(gate->pending) {
        if(gate->token) {
            (void)resources_release_request(gate->resources,SERVICE_SD,gate->token);
            (void)resources_release_confirm(gate->resources,SERVICE_SD,gate->token);
            gate->token=0;
        } else resources_cancel_pending(gate->resources,SERVICE_SD,gate->generation);
        gate->pending=false;
        return;
    }
    if(gate->token) sd_catalog_cancel(gate->catalog);
}
bool linux_sd_gate_command(void *context,cd_command_t command)
{ return sd_view_command(((sd_gate_t *)context)->audio,command); }
app_snapshot_t linux_network_operation(void *context,uint32_t now_ms)
{
    (void)now_ms;
    return network_runner_snapshot(context).operation;
}
void linux_microphone_cancel_intent(void *context)
{ mic_cancel(context); }
sd_play_snapshot_t linux_sd_gate_snapshot(void *context)
{ return sd_view_snapshot(((sd_gate_t *)context)->audio); }
bool linux_sd_gate_snapshot_try(void *context,sd_play_snapshot_t *snapshot)
{ return sd_audio_snapshot_try(((sd_gate_t *)context)->audio,snapshot); }
void linux_sd_gate_poll(sd_gate_t *gate)
{
    if(gate->pending) {
        sd_gate_start(gate);
        if(gate->pending) return;
    }
    if(!gate->token) return;
    sd_snapshot_t state;
    if(!sd_catalog_snapshot_try(gate->catalog,&state)) return;
    if(state.revision==gate->start_revision || state.state==SD_SCANNING ||
       atomic_load(&gate->catalog->refresh)) return;
    (void)resources_release_request(gate->resources,SERVICE_SD,gate->token);
    (void)resources_release_confirm(gate->resources,SERVICE_SD,gate->token);
    gate->token=0;
}

bool linux_network_gate_begin(network_gate_t *gate)
{
    if(gate->token) return true;
    resource_grant_t grant=resources_request(gate->resources,SERVICE_NETWORK,
        ++gate->generation,RESOURCE_NETWORK_CONTROL,true);
    if(grant.result!=RESOURCE_GRANTED) {
        resources_cancel_pending(gate->resources,SERVICE_NETWORK,gate->generation);
        return false;
    }
    gate->token=grant.token; return true;
}
void linux_network_gate_poll(network_gate_t *gate)
{
    network_snapshot_t state=network_runner_snapshot(gate->runner);
    if(!gate->token && (state.cellular_running || state.wifi_running || state.pending))
        (void)linux_network_gate_begin(gate);
    if(!gate->token || state.pending || state.cellular_running || state.cellular.busy ||
       state.wifi_running || state.wifi.busy) return;
    (void)resources_release_request(gate->resources,SERVICE_NETWORK,gate->token);
    if(state.cellular_fault || state.wifi_fault)
        (void)resources_uncertain(gate->resources,SERVICE_NETWORK,gate->token);
    else (void)resources_release_confirm(gate->resources,SERVICE_NETWORK,gate->token);
    gate->token=0;
}
bool linux_network_gate_wifi(void *context,wifi_action_t action,const wifi_network_t *network,const char *secret)
{
    network_gate_t *gate=context;
    if(!linux_network_gate_begin(gate)) return false;
    bool accepted=network_runner_wifi(gate->runner,action,network,secret);
    if(!accepted) linux_network_gate_poll(gate);
    return accepted;
}
bool linux_network_gate_cell(void *context,cellular_action_t action,const char *value)
{
    network_gate_t *gate=context;
    if(!linux_network_gate_begin(gate)) return false;
    bool accepted=network_runner_cell(gate->runner,action,value);
    if(!accepted) linux_network_gate_poll(gate);
    return accepted;
}
bool linux_runtime_time_submit(void *context,app_command_kind_t kind,unsigned value,
                                const char *text)
{
    time_runner_t *runner=context;
    return (kind==APP_TIME_SET?time_runner_set(runner,text):
        time_runner_submit(runner,kind,value))==APP_ACCEPTED;
}
time_status_t linux_runtime_time_snapshot(void *context)
{ return time_runner_snapshot(context).status; }
