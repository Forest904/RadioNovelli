#define _GNU_SOURCE
#include "src/platform/audio/async_audio.h"
#include "src/platform/workers/release.h"
#include <string.h>
#include <time.h>

static void result_locked(async_audio_t *a,audio_result_t result)
{
    /* The worker never discards a terminal result. If the consumer is slow,
     * it waits on the same condition used when poll drains the queue. */
    while(a->result_count==ASYNC_AUDIO_CAPACITY && !a->closing)
        pthread_cond_wait(&a->wake,&a->mutex);
    if(a->closing) return;
    unsigned tail=(a->result_head+a->result_count)%ASYNC_AUDIO_CAPACITY;
    a->results[tail]=result;
    ++a->result_count;
}
static void *worker(void *context)
{
    async_audio_t *a=context;
    pthread_mutex_lock(&a->mutex);
    bool retry_controls=false;
    while(!a->closing) {
        async_audio_command_t command={0};
        bool have=false;
        if(a->stop_pending) {
            command.stop=true; command.request=a->stop_request;
            a->stop_pending=false; have=true;
            /* Starts queued before Stop belong to an obsolete generation. */
            a->command_head=0; a->command_count=0;
        } else if(a->command_count) {
            command=a->commands[a->command_head];
            a->command_head=(a->command_head+1)%ASYNC_AUDIO_CAPACITY;
            --a->command_count; have=true;
        }
        uint32_t now=a->clock_ms;
        bool controls=a->controls_pending || retry_controls;
        bool retry=retry_controls && !a->controls_pending;
        retry_controls=false;
        unsigned volume=a->volume;
        bool muted=a->muted;
        a->controls_pending=false;
        pthread_mutex_unlock(&a->mutex);
        if(have) {
            if(command.stop) {
                if(a->upstream.stop(a->upstream.context,command.request)) {
                    pthread_mutex_lock(&a->mutex);
                    result_locked(a,(audio_result_t){command.request,AUDIO_RELEASED});
                    pthread_mutex_unlock(&a->mutex);
                }
            } else if(!a->upstream.start(a->upstream.context,command.source,
                                         command.item,command.request,command.now)) {
                pthread_mutex_lock(&a->mutex);
                result_locked(a,(audio_result_t){command.request,AUDIO_FAILED});
                pthread_mutex_unlock(&a->mutex);
            }
        }
        if(controls && a->set_controls &&
           !a->set_controls(a->controls_context,volume,muted)) {
            pthread_mutex_lock(&a->mutex);
            if(retry) a->controls_failed=true;
            else retry_controls=true;
            pthread_mutex_unlock(&a->mutex);
        }
        audio_result_t result;
        for(unsigned n=0;n<8 && a->upstream.poll(a->upstream.context,now,&result);++n) {
            unsigned frequency=0;
            if(result.event==AUDIO_STARTED && a->upstream.fm_frequency)
                frequency=a->upstream.fm_frequency(a->upstream.context);
            pthread_mutex_lock(&a->mutex);
            if(frequency) a->fm_frequency=frequency;
            result_locked(a,result);
            pthread_mutex_unlock(&a->mutex);
        }
        pthread_mutex_lock(&a->mutex);
        if(a->tuner_rds) {
            a->published_rds=*a->tuner_rds;
            a->published_reception=*a->tuner_reception;
        }
        if(!a->closing && !a->stop_pending && !a->command_count && !a->controls_pending) {
            struct timespec deadline;
            clock_gettime(CLOCK_REALTIME,&deadline);
            deadline.tv_nsec+=5000000L;
            if(deadline.tv_nsec>=1000000000L) { ++deadline.tv_sec; deadline.tv_nsec-=1000000000L; }
            pthread_cond_timedwait(&a->wake,&a->mutex,&deadline);
        }
    }
    pthread_mutex_unlock(&a->mutex);
    return NULL;
}
bool async_audio_start(async_audio_t *a,audio_port_t upstream)
{
    if(!a || !upstream.start || !upstream.stop || !upstream.poll) return false;
    memset(a,0,sizeof(*a)); a->upstream=upstream;
    if(pthread_mutex_init(&a->mutex,NULL)) return false;
    if(pthread_cond_init(&a->wake,NULL)) { pthread_mutex_destroy(&a->mutex); return false; }
    if(pthread_create(&a->thread,NULL,worker,a)) {
        pthread_cond_destroy(&a->wake); pthread_mutex_destroy(&a->mutex); return false;
    }
    a->started=true; return true;
}
static bool start(void *context,radio_source_t source,unsigned item,uint32_t request,uint32_t now)
{
    async_audio_t *a=context;
    pthread_mutex_lock(&a->mutex);
    bool accepted=!a->closing && a->command_count<ASYNC_AUDIO_CAPACITY;
    if(accepted) {
        unsigned tail=(a->command_head+a->command_count)%ASYNC_AUDIO_CAPACITY;
        a->commands[tail]=(async_audio_command_t){false,source,item,request,now};
        ++a->command_count; pthread_cond_signal(&a->wake);
    }
    pthread_mutex_unlock(&a->mutex); return accepted;
}
static bool stop(void *context,uint32_t request)
{
    async_audio_t *a=context;
    pthread_mutex_lock(&a->mutex);
    a->stop_pending=true; a->stop_request=request;
    pthread_cond_signal(&a->wake);
    pthread_mutex_unlock(&a->mutex);
    return false; /* Only the worker can confirm upstream release. */
}
static bool poll(void *context,uint32_t now,audio_result_t *result)
{
    async_audio_t *a=context;
    pthread_mutex_lock(&a->mutex);
    a->clock_ms=now;
    bool available=a->result_count>0;
    if(available) {
        *result=a->results[a->result_head];
        a->result_head=(a->result_head+1)%ASYNC_AUDIO_CAPACITY;
        --a->result_count; pthread_cond_signal(&a->wake);
    }
    pthread_mutex_unlock(&a->mutex); return available;
}
static unsigned fm_frequency(void *context)
{
    async_audio_t *a=context;
    pthread_mutex_lock(&a->mutex);
    unsigned frequency=a->fm_frequency;
    pthread_mutex_unlock(&a->mutex); return frequency;
}
audio_port_t async_audio_port(async_audio_t *a)
{
    audio_port_t port=a->upstream;
    port.context=a; port.start=start; port.stop=stop; port.poll=poll;
    port.fm_frequency=fm_frequency;
    return port;
}
void async_audio_bind_tuner(async_audio_t *a,const fm_rds_t *rds,const radio_reception_t *reception)
{
    pthread_mutex_lock(&a->mutex);
    a->tuner_rds=rds;
    a->tuner_reception=reception;
    pthread_mutex_unlock(&a->mutex);
}
void async_audio_tuner_snapshot(async_audio_t *a,fm_rds_t *rds,radio_reception_t *reception)
{
    pthread_mutex_lock(&a->mutex);
    *rds=a->published_rds;
    *reception=a->published_reception;
    pthread_mutex_unlock(&a->mutex);
}
void async_audio_bind_controls(async_audio_t *a,bool (*set)(void *,unsigned,bool),
                               void *context)
{
    pthread_mutex_lock(&a->mutex);
    a->set_controls=set; a->controls_context=context;
    pthread_mutex_unlock(&a->mutex);
}
bool async_audio_controls(async_audio_t *a,unsigned volume,bool muted)
{
    if(!a || !a->started || volume>100) return false;
    pthread_mutex_lock(&a->mutex);
    bool accepted=!a->closing;
    if(accepted && (!a->controls_set || a->volume!=volume || a->muted!=muted)) {
        a->volume=volume; a->muted=muted; a->controls_pending=true;
        a->controls_set=true;
        pthread_cond_signal(&a->wake);
    }
    pthread_mutex_unlock(&a->mutex); return accepted;
}
bool async_audio_controls_failed(async_audio_t *a)
{
    pthread_mutex_lock(&a->mutex);
    bool failed=a->controls_failed;
    a->controls_failed=false;
    pthread_mutex_unlock(&a->mutex); return failed;
}
bool async_audio_close(async_audio_t *a)
{
    if(!a || !a->started) return false;
    pthread_mutex_lock(&a->mutex);
    a->closing=true; pthread_cond_broadcast(&a->wake);
    pthread_mutex_unlock(&a->mutex);
    bool okay=worker_release(&a->release,a->thread,5000);
    if(!okay) return false;
    pthread_cond_destroy(&a->wake); pthread_mutex_destroy(&a->mutex);
    a->started=false; return okay;
}
