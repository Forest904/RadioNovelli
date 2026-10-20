#define _POSIX_C_SOURCE 200809L
#include "application/browser_session.h"
#include "browser/client.h"
#include <pthread.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

enum { BROWSER_COMMAND_CAPACITY=64 };
typedef enum { BROWSER_SEND, BROWSER_TEXT, BROWSER_START, BROWSER_RESET } browser_command_kind_t;
typedef struct {
    browser_command_kind_t kind;
    char operation[16];
    char text[2049];
} browser_command_t;
struct browser_session {
    pthread_mutex_t mutex;
    pthread_cond_t wake;
    pthread_t thread;
    browser_client_t client;
    browser_command_t commands[BROWSER_COMMAND_CAPACITY];
    unsigned head,count,high_water;
    browser_snapshot_t snapshot;
    uint64_t generation;
    uint32_t now;
    bool started,closing,stop_pending,ack_pending,retire_pending,shutdown_safe;
};

static void publish(browser_session_t *s)
{
    browser_client_t *c=&s->client;
    pthread_mutex_lock(&s->mutex);
    s->snapshot=(browser_snapshot_t){.generation=s->generation,.revision=c->revision,
        .active=c->active,.closing=c->closing,.failed=c->failed,.process_id=(int)c->pid,
        .frame=c->frame,.frame_size=c->frame_size,.frame_height=c->frame_height};
    memcpy(s->snapshot.status,c->status,sizeof(c->status));
    memcpy(s->snapshot.url,c->url,sizeof(c->url));
    pthread_mutex_unlock(&s->mutex);
}
static void *worker(void *context)
{
    browser_session_t *s=context;
    browser_client_init(&s->client);
    pthread_mutex_lock(&s->mutex);
    while(!s->closing) {
        browser_command_t command={0};
        bool have=false,stop=s->stop_pending,ack=s->ack_pending,retire=s->retire_pending;
        uint32_t now=s->now;
        s->stop_pending=s->ack_pending=s->retire_pending=false;
        if(stop) {
            memset(s->commands,0,sizeof(s->commands));
            s->head=s->count=0;
        }
        else if(s->count) {
            command=s->commands[s->head];
            s->head=(s->head+1)%BROWSER_COMMAND_CAPACITY;
            --s->count; have=true;
        }
        pthread_mutex_unlock(&s->mutex);
        if(stop) browser_client_stop(&s->client,now);
        if(retire) { free(s->client.retired_frame); s->client.retired_frame=NULL; }
        if(ack) (void)browser_client_send(&s->client,"{\"command\":\"frame_ready\"}\n");
        if(have) switch(command.kind) {
        case BROWSER_START:
            (void)browser_client_start(&s->client);
            pthread_mutex_lock(&s->mutex); ++s->generation; pthread_mutex_unlock(&s->mutex);
            break;
        case BROWSER_SEND: (void)browser_client_send(&s->client,command.text); break;
        case BROWSER_TEXT: (void)browser_client_text(&s->client,command.operation,command.text); break;
        case BROWSER_RESET: if(!s->client.active) (void)browser_client_destroy(&s->client); break;
        }
        memset(&command,0,sizeof(command));
        browser_client_poll(&s->client,now);
        publish(s);
        pthread_mutex_lock(&s->mutex);
        if(!s->closing && !s->stop_pending && !s->ack_pending && !s->retire_pending && !s->count) {
            struct timespec deadline;
            clock_gettime(CLOCK_REALTIME,&deadline);
            deadline.tv_nsec+=5000000L;
            if(deadline.tv_nsec>=1000000000L) { ++deadline.tv_sec; deadline.tv_nsec-=1000000000L; }
            pthread_cond_timedwait(&s->wake,&s->mutex,&deadline);
        }
    }
    uint32_t final_now=s->now;
    pthread_mutex_unlock(&s->mutex);
    if(s->client.active) browser_client_stop(&s->client,final_now);
    /* Final reaping runs after presentation teardown, never in LVGL. */
    for(unsigned i=0;i<1600 && s->client.active;++i) {
        browser_client_poll(&s->client,final_now+i*5);
        struct timespec pause={0,5000000}; nanosleep(&pause,NULL);
    }
    s->shutdown_safe=!s->client.active;
    if(s->shutdown_safe) (void)browser_client_destroy(&s->client);
    return NULL;
}
browser_session_t *browser_session_create(void)
{
    browser_session_t *s=calloc(1,sizeof(*s));
    if(!s) return NULL;
    if(pthread_mutex_init(&s->mutex,NULL)) { free(s); return NULL; }
    if(pthread_cond_init(&s->wake,NULL)) { pthread_mutex_destroy(&s->mutex); free(s); return NULL; }
    if(pthread_create(&s->thread,NULL,worker,s)) {
        pthread_cond_destroy(&s->wake); pthread_mutex_destroy(&s->mutex); free(s); return NULL;
    }
    s->started=true; return s;
}
static bool submit(browser_session_t *s,browser_command_t command)
{
    if(!s || !s->started) return false;
    pthread_mutex_lock(&s->mutex);
    bool accepted=!s->closing && s->count<BROWSER_COMMAND_CAPACITY;
    if(accepted) {
        s->commands[(s->head+s->count)%BROWSER_COMMAND_CAPACITY]=command;
        ++s->count;
        if(s->count>s->high_water) s->high_water=s->count;
        pthread_cond_signal(&s->wake);
    }
    pthread_mutex_unlock(&s->mutex);
    memset(&command,0,sizeof(command));
    return accepted;
}
bool browser_session_command(browser_session_t *s,const char *json)
{
    if(!json || strlen(json)>2048) return false;
    browser_command_t command={.kind=BROWSER_SEND};
    strcpy(command.text,json);
    bool accepted=submit(s,command);
    memset(&command,0,sizeof(command)); return accepted;
}
bool browser_session_text(browser_session_t *s,const char *operation,const char *value)
{
    if(!operation || !value || strlen(operation)>=16 || strlen(value)>2048) return false;
    browser_command_t command={.kind=BROWSER_TEXT};
    strcpy(command.operation,operation); strcpy(command.text,value);
    bool accepted=submit(s,command);
    memset(&command,0,sizeof(command)); return accepted;
}
bool browser_session_open(browser_session_t *s)
{ return submit(s,(browser_command_t){.kind=BROWSER_START}); }
void browser_session_stop(browser_session_t *s,uint32_t now)
{
    if(!s || !s->started) return;
    pthread_mutex_lock(&s->mutex);
    s->now=now; s->stop_pending=true;
    pthread_cond_signal(&s->wake);
    pthread_mutex_unlock(&s->mutex);
}
bool browser_session_frame_presented(browser_session_t *s)
{
    if(!s || !s->started) return false;
    pthread_mutex_lock(&s->mutex);
    bool accepted=!s->closing && !s->ack_pending;
    if(accepted) { s->ack_pending=true; pthread_cond_signal(&s->wake); }
    pthread_mutex_unlock(&s->mutex); return accepted;
}
void browser_session_frame_retired(browser_session_t *s)
{
    if(!s || !s->started) return;
    pthread_mutex_lock(&s->mutex);
    s->retire_pending=true; pthread_cond_signal(&s->wake);
    pthread_mutex_unlock(&s->mutex);
}
bool browser_session_reset(browser_session_t *s)
{ return submit(s,(browser_command_t){.kind=BROWSER_RESET}); }
browser_snapshot_t browser_session_snapshot(browser_session_t *s,uint32_t now)
{
    browser_snapshot_t snapshot={0};
    if(!s || !s->started) return snapshot;
    pthread_mutex_lock(&s->mutex);
    s->now=now; snapshot=s->snapshot;
    pthread_mutex_unlock(&s->mutex); return snapshot;
}
bool browser_session_destroy(browser_session_t *s)
{
    if(!s) return false;
    pthread_mutex_lock(&s->mutex);
    s->closing=true; pthread_cond_broadcast(&s->wake);
    pthread_mutex_unlock(&s->mutex);
    bool okay=pthread_join(s->thread,NULL)==0 && s->shutdown_safe;
    pthread_cond_destroy(&s->wake); pthread_mutex_destroy(&s->mutex);
    free(s); return okay;
}
