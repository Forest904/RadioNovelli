#include "platform/preferences_runner.h"
#include <stdio.h>
#include <string.h>

void preferences_runner_init(preferences_runner_t *r,radio_preferences_t initial)
{
    memset(r,0,sizeof(*r));
    r->committed=r->pending=initial;
    preferences_writer_init(&r->writer);
}

radio_preferences_t preferences_runner_snapshot(const radio_view_t *view,
                                                 const controls_t *controls)
{
    return (radio_preferences_t){.eq=view->eq,.volume=controls->volume,.brightness=view->brightness,
        .timeout_seconds=view->timeout_seconds,.timezone=view->timezone,
        .last_fm_khz=view->fm_draft,
        .page=view->page>=PAGE_CAMERA?PAGE_SETTINGS:
              view->page==PAGE_HOME && view->resume_available?view->resume_page:view->page,
        .radio_tab=view->radio_tab,.music_tab=view->music_tab,
        .focus_fm=view->focus[RADIO_FM]};
}

app_save_state_t preferences_runner_step(preferences_runner_t *r,app_runtime_t *runtime,
    radio_preferences_t current,bool cache_pending,uint32_t now_ms)
{
    if(preferences_writer_poll(&r->writer)) {
        app_runtime_writer_finished(runtime,SERVICE_PREFERENCES,
            r->writer.success && !r->writer.blocked);
        if(r->writer.success) {
            r->committed=r->writer.snapshot;
            r->saved_once=true;
        }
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
                if(!preferences_writer_start(&r->writer,&current))
                    app_runtime_writer_finished(runtime,SERVICE_PREFERENCES,false);
                r->changed_at=now_ms;
            }
        }
    } else r->changed_at=0;
    return app_runtime_save_feedback(runtime,r->writer.running,r->writer.blocked,
        !memcmp(&current,&r->writer.snapshot,sizeof(current)),
        memcmp(&current,&r->committed,sizeof(current)),r->saved_once);
}

void preferences_runner_drain(preferences_runner_t *r,app_runtime_t *runtime)
{
    bool joined=preferences_writer_close(&r->writer);
    app_runtime_writer_finished(runtime,SERVICE_PREFERENCES,
        joined && r->writer.success && !r->writer.blocked);
    if(joined && r->writer.success && !r->writer.blocked)
        r->committed=r->writer.snapshot;
}

void preferences_runner_final(preferences_runner_t *r,app_runtime_t *runtime,
    radio_preferences_t current,uint32_t now_ms)
{
    if(!memcmp(&current,&r->committed,sizeof(current))) return;
    if(!app_runtime_final_preferences_request(runtime,now_ms?now_ms:1)) return;
    bool started=preferences_writer_start(&r->writer,&current);
    bool joined=false;
    if(started) {
        joined=preferences_writer_close(&r->writer);
        printf("U27_PREFERENCES_FINAL committed=%u\n",r->writer.success);
    }
    app_runtime_writer_finished(runtime,SERVICE_PREFERENCES,
        started && joined && r->writer.success && !r->writer.blocked);
}

bool preferences_runner_blocked(const preferences_runner_t *r)
{ return r->writer.blocked; }
