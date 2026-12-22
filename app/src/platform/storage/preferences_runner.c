#include "src/platform/storage/preferences_runner.h"
#include <stdio.h>
#include <string.h>

void preferences_runner_init(preferences_runner_t *r,radio_preferences_t initial,bool main_present)
{
    memset(r,0,sizeof(*r));
    r->committed=r->pending=initial;
    r->main_present=main_present;
    preferences_writer_init(&r->writer);
}

static bool start_changed(preferences_runner_t *r,const radio_preferences_t *current)
{
    bool eq_changed=memcmp(&current->eq,&r->committed.eq,sizeof(current->eq))!=0;
    bool main_changed=memcmp(current,&r->committed,offsetof(radio_preferences_t,eq))!=0;
    /* A legacy app reads EQ only alongside a usable preferences record. */
    return preferences_writer_start(&r->writer,current,main_changed || !r->main_present,eq_changed);
}

static void record_committed(preferences_runner_t *r)
{
    if(r->writer.main_committed) {
        memcpy(&r->committed,&r->writer.snapshot,offsetof(radio_preferences_t,eq));
        r->main_present=true;
    }
    if(r->writer.eq_committed) r->committed.eq=r->writer.snapshot.eq;
    if(r->writer.success) r->saved_once=true;
}

app_save_state_t preferences_runner_step(preferences_runner_t *r,app_runtime_t *runtime,
    radio_preferences_t current,bool cache_pending,uint32_t now_ms)
{
    if(preferences_writer_poll(&r->writer)) {
        app_runtime_writer_finished(runtime,SERVICE_PREFERENCES,
            r->writer.success && !r->writer.blocked);
        record_committed(r);
    }
    if(memcmp(&current,&r->committed,sizeof(current))) {
        if(memcmp(&current,&r->pending,sizeof(current))) {
            r->pending=current;
            r->changed_at=now_ms;
        }
        if(app_preferences_due(true,r->writer.running,r->writer.blocked,
                               cache_pending,now_ms,r->changed_at)) {
            if(app_runtime_writer_request(runtime,SERVICE_PREFERENCES,
               r->changed_at?r->changed_at:1)) {
                if(!start_changed(r,&current))
                    app_runtime_writer_finished(runtime,SERVICE_PREFERENCES,false);
                r->changed_at=now_ms;
            }
        }
    } else {
        r->pending=current;
        r->changed_at=0;
    }
    return app_runtime_save_feedback(runtime,r->writer.running,r->writer.blocked,
        !memcmp(&current,&r->writer.snapshot,sizeof(current)),
        memcmp(&current,&r->committed,sizeof(current)),r->saved_once);
}

void preferences_runner_drain(preferences_runner_t *r,app_runtime_t *runtime)
{
    bool joined=preferences_writer_close(&r->writer);
    app_runtime_writer_finished(runtime,SERVICE_PREFERENCES,
        joined && r->writer.success && !r->writer.blocked);
    if(!r->writer.running) record_committed(r);
}

void preferences_runner_final(preferences_runner_t *r,app_runtime_t *runtime,
    radio_preferences_t current,uint32_t now_ms)
{
    if(!memcmp(&current,&r->committed,sizeof(current))) return;
    if(!app_runtime_final_preferences_request(runtime,now_ms?now_ms:1)) return;
    bool started=start_changed(r,&current);
    bool joined=false;
    if(started) {
        joined=preferences_writer_close(&r->writer);
        if(!r->writer.running) record_committed(r);
        printf("U27_PREFERENCES_FINAL committed=%u\n",r->writer.success);
    }
    app_runtime_writer_finished(runtime,SERVICE_PREFERENCES,
        started && joined && r->writer.success && !r->writer.blocked);
}

bool preferences_runner_blocked(const preferences_runner_t *r)
{ return r->writer.blocked; }
