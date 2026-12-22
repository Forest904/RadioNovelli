#include "src/platform/storage/personal_runner.h"
#include "src/platform/storage/personal_store.h"
#include <stdio.h>
#include <string.h>

static void copy_record(personal_t *target,const personal_t *source,personal_record_t kind)
{
    if(kind==PERSONAL_FAVORITES) memcpy(target->favorites,source->favorites,sizeof(target->favorites));
    else target->presets=source->presets;
}

void personal_runner_init(personal_runner_t *runner,personal_t *value,bool persistent)
{
    preferences_writer_init(&runner->writer);
    runner->value=value;
    for(personal_record_t kind=PERSONAL_FAVORITES;kind<PERSONAL_RECORD_COUNT;++kind) {
        persist_read_status_t status=persistent?
            personal_store_load("/persist/radio4g-data/v1",kind,value):PERSIST_READ_IO;
        if(status!=PERSIST_READ_VALID && status!=PERSIST_READ_MISSING)
            value->status[kind]=PERSONAL_READONLY;
        if(persistent) printf("PERSONAL_LOAD kind=%u status=%u\n",kind,status);
    }
    runner->committed=*value;
}

static bool save_job(const char *directory,const void *context)
{
    const personal_runner_t *runner=context;
    return personal_store_save(directory,runner->kind,&runner->job_snapshot);
}

static void finish(personal_runner_t *runner,app_runtime_t *app,bool success)
{
    personal_t *value=runner->value;
    app_runtime_writer_finished(app,SERVICE_PREFERENCES,success);
    if(success) copy_record(&runner->committed,value,runner->kind);
    else copy_record(value,&runner->committed,runner->kind);
    value->status[runner->kind]=success?PERSONAL_SAVED:PERSONAL_FAILED;
    value->busy=false;
    runner->requested=false;
}

static bool start(personal_runner_t *runner,app_runtime_t *app,bool final)
{
    if(!runner->generation) runner->generation=1;
    uint64_t lease=final?app_runtime_final_preferences_request(app,runner->generation):
        app_runtime_writer_request(app,SERVICE_PREFERENCES,runner->generation);
    if(!lease) return false;
    runner->job_snapshot=*runner->value;
    return preferences_writer_start_job(&runner->writer,save_job,runner);
}

static void select_pending(personal_runner_t *runner)
{
    runner->kind=runner->value->status[PERSONAL_FAVORITES]==PERSONAL_PENDING?
        PERSONAL_FAVORITES:PERSONAL_PRESETS;
}

bool personal_runner_step(personal_runner_t *runner,app_runtime_t *app)
{
    if(!runner->value->busy) return false;
    if(runner->writer.running) {
        if(!preferences_writer_poll(&runner->writer)) return false;
        finish(runner,app,runner->writer.success && !runner->writer.blocked);
        return true;
    }
    if(!runner->requested) {
        select_pending(runner);
        /* The shared preferences writer is idle. Replace any deferred
         * autosave request so the explicit edit can obtain the same lease. */
        app_runtime_writer_cancel_pending(app,SERVICE_PREFERENCES);
        ++runner->generation;
        runner->requested=true;
    }
    if(start(runner,app,false)) return false;
    if(runner->writer.blocked || app_runtime_save_feedback(app,false,false,false,true,false)==APP_SAVE_UNCONFIRMED) {
        finish(runner,app,false);
        return true;
    }
    return false;
}

void personal_runner_drain(personal_runner_t *runner,app_runtime_t *app)
{
    if(!runner->value->busy) return;
    if(!runner->writer.running) {
        select_pending(runner);
        if(!start(runner,app,true)) { runner->writer.blocked=true; finish(runner,app,false); return; }
    }
    bool joined=preferences_writer_close(&runner->writer);
    if(!runner->writer.running) finish(runner,app,joined && runner->writer.success);
    else app_runtime_writer_finished(app,SERVICE_PREFERENCES,false);
}
