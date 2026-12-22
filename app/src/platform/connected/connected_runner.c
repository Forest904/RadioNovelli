#include "src/platform/connected/internal.h"

void connected_runner_error(connected_runner_t *r)
{
    if(!r->started) return;
    pthread_mutex_lock(&r->lock);
    if(r->errors<100) ++r->errors;
    pthread_cond_signal(&r->changed);
    pthread_mutex_unlock(&r->lock);
}
bool connected_runner_start(connected_runner_t *r)
{
    memset(r,0,sizeof(*r)); atomic_init(&r->closing,false);
    atomic_init(&r->cancel_music,false);
    atomic_init(&r->sync_cancel,true);
    atomic_init(&r->cancel_youtube,false);
    atomic_init(&r->support_cancel,true);
    if(pthread_mutex_init(&r->lock,NULL)) return false;
    pthread_condattr_t attr;
    if(pthread_condattr_init(&attr)) goto fail_mutex;
    int rc=pthread_condattr_setclock(&attr,CLOCK_MONOTONIC);
    if(!rc) rc=pthread_cond_init(&r->changed,&attr);
    pthread_condattr_destroy(&attr);
    if(rc) goto fail_mutex;
    connected_jobs_start(r);
    if(pthread_create(&r->thread,NULL,connected_work,r)) {
        pthread_mutex_lock(&r->lock);
        atomic_store(&r->closing,true);
        connected_jobs_network_locked(r,false);
        pthread_mutex_unlock(&r->lock);
        (void)connected_jobs_close(r);
        pthread_cond_destroy(&r->changed);
        goto fail_mutex;
    }
    r->started=true;
    if(!pthread_cond_init(&r->youtube_changed,NULL)) {
        if(!pthread_create(&r->youtube_thread,NULL,connected_youtube_work,r)) r->youtube_started=true;
        else pthread_cond_destroy(&r->youtube_changed);
    }
    if(!pthread_condattr_init(&attr)) {
        rc=pthread_condattr_setclock(&attr,CLOCK_MONOTONIC);
        if(!rc && !pthread_cond_init(&r->support_changed,&attr)) {
            if(!pthread_create(&r->support_thread,NULL,connected_support_work,r)) r->support_started=true;
            else pthread_cond_destroy(&r->support_changed);
        }
        pthread_condattr_destroy(&attr);
    }
    return true;
fail_mutex:
    pthread_mutex_destroy(&r->lock); return false;
}
void connected_runner_network(connected_runner_t *r,bool online)
{
    if(!r->started) return;
    pthread_mutex_lock(&r->lock);
    if(r->online!=online) {
        r->online=online;
        if(!online) atomic_store(&r->sync_cancel,true);
        if(online) r->pending=true;
        connected_jobs_network_locked(r,online);
        if(!online && r->youtube_started) connected_cancel_youtube_locked(r,YOUTUBE_OFFLINE);
        if(r->support_started) {
            if(!online) atomic_store(&r->support_cancel,true);
            pthread_cond_signal(&r->support_changed);
        }
        pthread_cond_signal(&r->changed);
    }
    pthread_mutex_unlock(&r->lock);
}
connected_catalog_t *connected_runner_take(connected_runner_t *r)
{
    if(!r->started) return NULL;
    pthread_mutex_lock(&r->lock);
    connected_catalog_t *c=r->ready; r->ready=NULL;
    pthread_mutex_unlock(&r->lock); return c;
}
bool connected_runner_close(connected_runner_t *r)
{
    if(!r->started) return true;
    connected_music_cancel(r);
    pthread_mutex_lock(&r->lock); atomic_store(&r->closing,true);
    atomic_store(&r->sync_cancel,true);
    connected_jobs_network_locked(r,false);
    if(r->support_started) {
        atomic_store(&r->support_cancel,true);
        pthread_cond_signal(&r->support_changed);
    }
    if(r->youtube_started) {
        connected_cancel_youtube_locked(r,YOUTUBE_IDLE);
        pthread_cond_signal(&r->youtube_changed);
    }
    pthread_cond_signal(&r->changed); pthread_mutex_unlock(&r->lock);
    if(r->support_started) {
        if(!radio_thread_reap(r->support_thread,7000)) return false;
        pthread_cond_destroy(&r->support_changed);
        r->support_started=false;
    }
    if(r->youtube_started) {
        if(!radio_thread_reap(r->youtube_thread,7000)) return false;
        pthread_cond_destroy(&r->youtube_changed);
        r->youtube_started=false;
    }
    if(!r->discovery_reaped) {
        if(!radio_thread_reap(r->thread,35000)) return false;
        r->discovery_reaped=true;
    }
    if(!connected_jobs_close(r)) return false;
    connected_catalog_free(r->ready); pthread_cond_destroy(&r->changed);
    pthread_mutex_destroy(&r->lock); r->started=false; return true;
}
bool connected_music_request(void *context,radio_source_t source)
{
    connected_runner_t *r=context;
    pthread_mutex_lock(&r->lock);
    bool accepted=r->music_started && r->configured && r->online && !r->recognizing && music_clip_begin(source);
    if(accepted) {
        ++r->music_generation; atomic_store(&r->cancel_music,false); r->recognizing=true;
        strcpy(r->music_result,"Riconoscimento in corso"); r->music_query[0]=0;
        pthread_cond_signal(&r->music_changed);
    } else if(!r->online) strcpy(r->music_result,"Rete assente");
    pthread_mutex_unlock(&r->lock); return accepted;
}
void connected_music_cancel(connected_runner_t *r)
{
    if(!r->started) return;
    pthread_mutex_lock(&r->lock); ++r->music_generation;
    atomic_store(&r->cancel_music,true); music_clip_cancel(); r->recognizing=false;
    r->music_result[0]=r->music_query[0]=0;
    if(r->music_started) pthread_cond_signal(&r->music_changed);
    pthread_mutex_unlock(&r->lock);
}
bool connected_music_snapshot(connected_runner_t *r,char result[512],char query[256])
{
    if(!r->started) return false;
    pthread_mutex_lock(&r->lock); bool available=r->configured && r->music_started;
    strcpy(result,r->music_result); strcpy(query,r->music_query);
    pthread_mutex_unlock(&r->lock); return available;
}
bool connected_directory_request(void *context,const web_directory_query_t *query)
{
    connected_runner_t *r=context;
    pthread_mutex_lock(&r->lock);
    bool accepted=r->directory_started && r->configured && !atomic_load(&r->closing);
    if(accepted) {
        atomic_store(&r->directory_cancel,true);
        ++r->directory_generation;
        r->directory_query=*query;
        r->directory_pending=true;
        r->directory_ready=false;
        pthread_cond_signal(&r->directory_changed);
    }
    pthread_mutex_unlock(&r->lock);
    return accepted;
}

bool connected_directory_take(connected_runner_t *r,web_directory_page_t *page)
{
    pthread_mutex_lock(&r->lock);
    bool available=r->directory_ready;
    if(available) {
        *page=r->directory_page;
        r->directory_ready=false;
    }
    pthread_mutex_unlock(&r->lock);
    return available;
}
