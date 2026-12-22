#include "src/platform/connected/internal.h"

void connected_support_enable(void *context,bool enabled)
{
    connected_runner_t *r=context;
    if(!r->support_started) return;
    struct timespec now;
    clock_gettime(CLOCK_MONOTONIC,&now);
    pthread_mutex_lock(&r->lock);
    if(!atomic_load(&r->closing)) {
        r->support_until=enabled?now.tv_sec+1800:0;
        if(enabled) r->support_sent=false;
        ++r->support_generation;
        atomic_store(&r->support_cancel,true);
        pthread_cond_signal(&r->support_changed);
    }
    pthread_mutex_unlock(&r->lock);
}

static char *pending_support(const connected_config_t *cfg,const atomic_bool *cancel,unsigned *delay)
{
    connected_reply_t reply={0};
    char *body=NULL;
    if(connected_support_exchange(cfg,NULL,cancel,&reply) && reply.status==200 && reply.data) {
        cJSON *offer=cJSON_ParseWithLengthOpts((const char *)reply.data,reply.size+1,NULL,true);
        const char *id=cJSON_GetStringValue(cJSON_GetObjectItemCaseSensitive(offer,"request"));
        if(id && strlen(id)==32 && strspn(id,"0123456789abcdef")==32 &&
           cJSON_GetArraySize(offer)==1 && !atomic_load(cancel))
            body=support_report_collect(id);
        cJSON_Delete(offer);
    }
    if(reply.retry_after>*delay) *delay=reply.retry_after;
    connected_reply_close(&reply);
    return body;
}

void *connected_support_work(void *context)
{
    connected_runner_t *r=context;
    connected_config_t cfg;
    if(!connected_config_read(DIRECTORY "/connected.json",&cfg)) return NULL;
    unsigned char hash[SHA256_DIGEST_LENGTH];
    if(!SHA256((const unsigned char *)cfg.token,strlen(cfg.token),hash)) {
        explicit_bzero(&cfg,sizeof(cfg));
        return NULL;
    }
    char *body=NULL;
    uint64_t generation=0;
    time_t next=0;
    pthread_mutex_lock(&r->lock);
    snprintf(r->support_id,sizeof(r->support_id),"%02x%02x%02x%02x",hash[0],hash[1],hash[2],hash[3]);
    explicit_bzero(hash,sizeof(hash));
    while(!atomic_load(&r->closing)) {
        struct timespec now;
        clock_gettime(CLOCK_MONOTONIC,&now);
        if(generation!=r->support_generation || r->support_until-now.tv_sec<=12) {
            free(body);
            body=NULL;
            generation=r->support_generation;
            next=0;
        }
        if(!r->online || r->support_until-now.tv_sec<=12) {
            pthread_cond_wait(&r->support_changed,&r->lock);
            continue;
        }
        if(now.tv_sec<next) {
            struct timespec due={.tv_sec=next<r->support_until?next:r->support_until};
            pthread_cond_timedwait(&r->support_changed,&r->lock,&due);
            continue;
        }
        atomic_store(&r->support_cancel,false);
        pthread_mutex_unlock(&r->lock);
        unsigned delay=20;
        if(!body) body=pending_support(&cfg,&r->support_cancel,&delay);
        bool uploaded=false;
        if(body && !atomic_load(&r->support_cancel)) {
            connected_reply_t reply={0};
            bool done=connected_support_exchange(&cfg,body,&r->support_cancel,&reply);
            uploaded=done && reply.status==204;
            if(uploaded || (done && (reply.status==400 || reply.status==404 || reply.status==409 || reply.status==413))) {
                free(body);
                body=NULL;
            }
            if(reply.retry_after>delay) delay=reply.retry_after;
            connected_reply_close(&reply);
        }
        pthread_mutex_lock(&r->lock);
        if(generation==r->support_generation && uploaded) r->support_sent=true;
        clock_gettime(CLOCK_MONOTONIC,&now);
        next=now.tv_sec+delay;
    }
    pthread_mutex_unlock(&r->lock);
    free(body);
    explicit_bzero(&cfg,sizeof(cfg));
    return NULL;
}
