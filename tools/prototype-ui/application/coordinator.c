#include "application/coordinator.h"
#include <string.h>

static void changed(app_coordinator_t *app)
{
    ++app->state.revision;
    app->state.pending_commands=app->command_count;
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

app_submit_result_t app_submit(app_coordinator_t *app, app_command_kind_t kind,
                               int32_t value, unsigned item, uint64_t *id)
{
    if(!app || kind>=APP_COMMAND_COUNT) return APP_INVALID;
    if(kind==APP_STOP || kind==APP_CANCEL || kind==APP_SHUTDOWN) {
        if(app->state.shutdown) return APP_STOPPING;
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
        /* A late release is still evidence that the named lease was freed. */
        if(event.kind==APP_EVENT_RELEASED && event.lease_token)
            app->state.released_token=event.lease_token;
        if(event.command==APP_PREFERENCES) {
            if(event.id==app->state.preferences_id &&
               event.generation==app->state.preferences_generation)
                app->state.preferences=event.kind==APP_EVENT_COMMITTED?APP_IDLE:
                    event.kind==APP_EVENT_UNCERTAIN?APP_UNCERTAIN:
                    event.kind==APP_EVENT_FAILED?APP_FAILED:APP_RUNNING;
        } else if(event.id==app->state.request_id &&
                  event.generation==app->state.generation) {
            switch(event.kind) {
            case APP_EVENT_STARTED: app->state.observed=APP_RUNNING; break;
            case APP_EVENT_OBSERVED: app->state.observed=APP_IDLE; break;
            case APP_EVENT_FAILED: app->state.observed=APP_FAILED; break;
            case APP_EVENT_UNCERTAIN: app->state.observed=APP_UNCERTAIN; break;
            case APP_EVENT_RELEASED:
                app->state.observed=APP_IDLE;
                app->state.stopping=false;
                app->state.can_start=!app->state.shutdown;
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
