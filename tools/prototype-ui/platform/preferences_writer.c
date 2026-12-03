#define _GNU_SOURCE
#include "platform/preferences_writer.h"
#include "platform/thread_reap.h"
#include <errno.h>
#include <stdio.h>
#include <string.h>
static void *commit(void *context)
{
    preferences_writer_t *w=context;
    w->success=false;
    if(radio_persist_begin()) {
        const char *directory="/persist/radio4g-data/v1";
        w->success=w->save?w->save(directory,w->context):
            radio_preferences_save(directory,&w->snapshot);
        radio_persist_published(w->success);
        bool ended=radio_persist_end();
        w->success=w->success && ended && persist_result_success(radio_persist_last_result());
    }
    fprintf(stderr,"%s committed=%u\n",w->save?"PERSONAL_SAVE":"U27_PREFERENCES_SAVE",w->success);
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
bool preferences_writer_start(preferences_writer_t *w,const radio_preferences_t *value)
{
    if(w->running || w->blocked) return false;
    w->snapshot=*value;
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
