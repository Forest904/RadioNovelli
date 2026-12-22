#include "src/platform/connected/internal.h"

void connected_cancel_youtube_locked(connected_runner_t *r,youtube_search_state_t state)
{
    ++r->youtube_generation;
    atomic_store(&r->cancel_youtube,true);
    r->youtube_pending=false;
    r->youtube_query[0]=0;
    r->youtube_result=(youtube_search_result_t){.state=state};
}

void *connected_youtube_work(void *context)
{
    connected_runner_t *r=context;
    connected_config_t cfg;
    bool configured=connected_config_read(DIRECTORY "/connected.json",&cfg) &&
        !strncmp(cfg.origin,"https://",8);
    pthread_mutex_lock(&r->lock);
    r->youtube_configured=configured;
    while(configured && !atomic_load(&r->closing)) {
        if(!r->youtube_pending) { pthread_cond_wait(&r->youtube_changed,&r->lock); continue; }
        uint64_t generation=r->youtube_generation;
        char query[YOUTUBE_QUERY_BYTES];
        strcpy(query,r->youtube_query);
        r->youtube_query[0]=0;
        r->youtube_pending=false;
        atomic_store(&r->cancel_youtube,false);
        pthread_mutex_unlock(&r->lock);
        youtube_search_result_t result=connected_youtube_search(&cfg,query,&r->cancel_youtube);
        explicit_bzero(query,sizeof(query));
        pthread_mutex_lock(&r->lock);
        if(r->youtube_generation==generation) r->youtube_result=result;
    }
    pthread_mutex_unlock(&r->lock);
    explicit_bzero(&cfg,sizeof(cfg));
    return NULL;
}

static bool youtube_submit(void *context,const char *query)
{
    connected_runner_t *r=context;
    if(!query || !*query || strlen(query)>=sizeof(r->youtube_query)) return false;
    pthread_mutex_lock(&r->lock);
    bool accepted=r->online && !atomic_load(&r->closing);
    connected_cancel_youtube_locked(r,accepted?YOUTUBE_SEARCHING:YOUTUBE_OFFLINE);
    if(accepted) {
        strcpy(r->youtube_query,query);
        r->youtube_pending=true;
        pthread_cond_signal(&r->youtube_changed);
    }
    pthread_mutex_unlock(&r->lock);
    return accepted;
}

static void youtube_cancel(void *context)
{
    connected_runner_t *r=context;
    pthread_mutex_lock(&r->lock);
    connected_cancel_youtube_locked(r,YOUTUBE_IDLE);
    pthread_mutex_unlock(&r->lock);
}

static youtube_search_result_t youtube_snapshot(void *context)
{
    connected_runner_t *r=context;
    pthread_mutex_lock(&r->lock);
    youtube_search_result_t result=r->youtube_result;
    pthread_mutex_unlock(&r->lock);
    return result;
}

youtube_search_port_t connected_youtube_port(connected_runner_t *r)
{
    if(!r->youtube_started) return (youtube_search_port_t){0};
    pthread_mutex_lock(&r->lock);
    bool configured=r->youtube_configured;
    pthread_mutex_unlock(&r->lock);
    return configured?(youtube_search_port_t){r,youtube_submit,youtube_cancel,youtube_snapshot}:
        (youtube_search_port_t){0};
}
