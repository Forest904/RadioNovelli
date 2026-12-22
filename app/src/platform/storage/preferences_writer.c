#define _GNU_SOURCE
#include "src/platform/storage/preferences_writer.h"
#include "src/platform/workers/thread_reap.h"
#include <errno.h>
#include <stdio.h>
#include <string.h>
static bool commit_record(preferences_writer_t *w,bool equalizer)
{
    if(!radio_persist_begin()) {
        persist_result_t result=radio_persist_last_result();
        fprintf(stderr,"PREFERENCES_BEGIN error=%u phase=%u\n",result.error,result.phase);
        return false;
    }
    const char *directory="/persist/radio4g-data/v1";
    persist_record_result_t record=w->save?
        (w->save(directory,w->context)?PERSIST_RECORD_SAVED:PERSIST_RECORD_UNCERTAIN):
        equalizer?radio_preferences_save_eq(directory,&w->snapshot.eq):
        radio_preferences_save_main(directory,&w->snapshot);
    if(record==PERSIST_RECORD_SAVED) radio_persist_published(true);
    else if(record==PERSIST_RECORD_UNCERTAIN) radio_persist_published(false);
    else if(record==PERSIST_RECORD_ABORTED) radio_persist_aborted();
    bool ended=radio_persist_end();
    persist_result_t result=radio_persist_last_result();
    if(result.error!=PERSIST_ERROR_NONE)
        fprintf(stderr,"PREFERENCES_END error=%u phase=%u ro=%u category=%u\n",
            result.error,result.phase,result.release_confirmed,persist_error_detail(result).category);
    return ended && (persist_result_success(result) ||
        (record==PERSIST_RECORD_UNCHANGED && result.release_confirmed &&
         result.error==PERSIST_ERROR_NONE));
}
static void *commit(void *context)
{
    preferences_writer_t *w=context;
    if(w->save) {
        w->success=commit_record(w,false);
        fprintf(stderr,"PERSONAL_SAVE committed=%u\n",w->success);
    } else {
        w->main_committed=w->save_main && commit_record(w,false);
        w->eq_committed=w->save_eq && (!w->save_main || w->main_committed) && commit_record(w,true);
        w->success=(!w->save_main || w->main_committed) && (!w->save_eq || w->eq_committed);
        fprintf(stderr,"U27_PREFERENCES_SAVE committed=%u preferences=%u/%u eq=%u/%u\n",
            w->success,w->main_committed,w->save_main,w->eq_committed,w->save_eq);
    }
    atomic_store(&w->done,true);
    return NULL;
}
void preferences_writer_init(preferences_writer_t *w)
{ memset(w,0,sizeof(*w)); atomic_init(&w->done,false); }
bool preferences_writer_start_job(preferences_writer_t *w,
    bool (*save)(const char *directory,const void *context),const void *context)
{
    if(w->running || w->blocked) return false;
    w->save=save; w->context=context; w->success=false;
    atomic_store(&w->done,false);
    if(pthread_create(&w->thread,NULL,commit,w)) { w->blocked=true; return false; }
    w->running=true; return true;
}
bool preferences_writer_start(preferences_writer_t *w,const radio_preferences_t *value,
                              bool save_main,bool save_eq)
{
    if(w->running || w->blocked) return false;
    w->snapshot=*value;
    w->save_main=save_main;
    w->save_eq=save_eq;
    w->main_committed=w->eq_committed=false;
    return preferences_writer_start_job(w,NULL,NULL);
}
bool preferences_writer_close(preferences_writer_t *w)
{
    if(!w->running) return !w->blocked;
    if(!radio_thread_reap(w->thread,5000)) { w->blocked=true; return false; }
    w->running=false;
    /* A failed end may follow a successful rename. Never replay an uncertain
     * transaction or remount on every UI tick; preserve it for inspection. */
    if(!w->success) w->blocked=true;
    return !w->blocked;
}
bool preferences_writer_poll(preferences_writer_t *w)
{
    if(!w->running || !atomic_load(&w->done)) return false;
    int result=pthread_tryjoin_np(w->thread,NULL);
    if(result==EBUSY) return false;
    if(result) {
        fprintf(stderr,"U27_PREFERENCES_JOIN error=%d\n",result);
        w->blocked=true;
        return false;
    }
    w->running=false;
    if(!w->success) w->blocked=true;
    return true;
}
