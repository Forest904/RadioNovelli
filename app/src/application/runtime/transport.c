#include "src/application/runtime/internal.h"

static app_command_kind_t intent_kind(const app_transport_t *intent);

static bool dispatch(const app_transport_t *intent)
{
    switch(intent->kind) {
    case APP_TRANSPORT_VIDEO:
        return intent->dispatch.video(intent->context,intent->video);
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

void runtime_observe_dispatch(app_runtime_t *runtime,const app_transport_t *intent,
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

void runtime_dispatch_intent(app_runtime_t *runtime,app_transport_t intent,uint32_t now_ms)
{
    app_command_kind_t kind=intent_kind(&intent);
    runtime_publish(runtime,(app_event_t){APP_EVENT_STARTED,kind,intent.id,intent.generation,0},now_ms);
    bool accepted=dispatch(&intent);
    runtime_observe_dispatch(runtime,&intent,accepted?APP_DISPATCH_ACCEPTED:APP_DISPATCH_REJECTED);
    /* Acceptance only records transport delivery. Ownership and release are
     * reported separately by the corresponding worker/lease observer. */
    runtime_publish(runtime,(app_event_t){accepted?APP_EVENT_OBSERVED:APP_EVENT_FAILED,
        kind,intent.id,intent.generation,0},now_ms);
    memset(&intent,0,sizeof(intent));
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

bool runtime_post(app_runtime_t *runtime,app_transport_t intent)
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

bool runtime_post_cancel(app_runtime_t *runtime,app_transport_t intent)
{
    if(!runtime || runtime->coordinator.state.shutdown) return false;
    unsigned kept=0;
    for(unsigned i=0;i<runtime->transport_count;++i) {
        unsigned index=(runtime->transport_head+i)%APP_TRANSPORT_CAPACITY;
        app_transport_t *queued=&runtime->transports[index];
        if(cancels_queued(&intent,queued)) runtime_observe_dispatch(runtime,queued,APP_DISPATCH_CANCELLED);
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
        runtime_observe_dispatch(runtime,old,APP_DISPATCH_CANCELLED);
    }
    if(!app_track_request(&runtime->coordinator,intent_kind(&intent),&intent.id,&intent.generation))
        return false;
    runtime->dispatch_observed[slot]=(app_dispatch_snapshot_t){
        intent.id,intent.generation,APP_DISPATCH_PENDING};
    runtime->cancellations[slot]=intent;
    runtime->cancellation_pending[slot]=true;
    return true;
}
