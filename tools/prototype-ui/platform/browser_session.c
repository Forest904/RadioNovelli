#define _GNU_SOURCE
#include "application/browser_session.h"
#include "platform/thread_reap.h"
#include "browser/client.h"
#include <pthread.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

enum { BROWSER_COMMAND_CAPACITY=64 };
typedef enum { BROWSER_SEND, BROWSER_TEXT, BROWSER_START, BROWSER_START_YOUTUBE, BROWSER_RESET } browser_command_kind_t;
typedef struct {
    browser_command_kind_t kind;
    uint64_t id,generation;
    char operation[16];
    char text[2049];
} browser_command_t;
struct browser_session {
    pthread_mutex_t mutex;
    pthread_cond_t wake;
    pthread_cond_t published;
    pthread_t thread;
    browser_client_t client;
    browser_command_t commands[BROWSER_COMMAND_CAPACITY];
    unsigned head,count,high_water;
    browser_snapshot_t snapshot;
    const unsigned char *youtube_front,*youtube_previous;
    app_coordinator_t coordinator;
    uint64_t stop_id,stop_generation;
    uint64_t generation;
    uint32_t now;
    bool started,closing,stop_pending,ack_pending,retire_pending,shutdown_safe,joined;
};

static void publish(browser_session_t *s)
{
    browser_client_t *c=&s->client;
    pthread_mutex_lock(&s->mutex);
    s->snapshot=(browser_snapshot_t){.generation=s->generation,.revision=c->revision,
        .active=c->active,.closing=c->closing,.failed=c->failed,.process_id=(int)c->pid,
        .frame=c->frame,.frame_size=c->frame_size,.frame_width=c->frame_width,
        .frame_height=c->frame_height,.frame_rgb565=c->frame_rgb565,
        .video_active=c->video_active,.youtube_ready=c->youtube_ready,.youtube_state=c->youtube_state,
        .youtube_attempt=c->youtube_attempt,.frame_attempt=c->frame_attempt,
        .operation=app_snapshot(&s->coordinator)};
    memcpy(s->snapshot.status,c->status,sizeof(c->status));
    memcpy(s->snapshot.url,c->url,sizeof(c->url));
    pthread_cond_broadcast(&s->published);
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
        s->client.display_frame=s->youtube_front;
        s->client.display_previous=s->youtube_previous;
        s->stop_pending=s->ack_pending=s->retire_pending=false;
        if(stop) {
            app_command_t request;
            if(app_take_command(&s->coordinator,&request)) {
                s->stop_id=request.id; s->stop_generation=request.generation;
            }
            memset(s->commands,0,sizeof(s->commands));
            s->head=s->count=0;
        }
        else if(s->count) {
            command=s->commands[s->head];
            app_command_t request;
            if(app_take_command(&s->coordinator,&request)) {
                command.id=request.id; command.generation=request.generation;
            }
            s->head=(s->head+1)%BROWSER_COMMAND_CAPACITY;
            --s->count; have=true;
        }
        if(stop || have) {
            (void)app_post_event(&s->coordinator,(app_event_t){APP_EVENT_STARTED,
                stop?APP_STOP:APP_BROWSER,stop?s->stop_id:command.id,
                stop?s->stop_generation:command.generation,0});
            app_step(&s->coordinator,0);
        }
        pthread_mutex_unlock(&s->mutex);
        if(stop) browser_client_stop(&s->client,now);
        if(retire) {
            if(!s->client.frame_rgb565) free(s->client.retired_frame);
            s->client.retired_frame=NULL;
        }
        if(ack) (void)browser_client_send(&s->client,"{\"command\":\"frame_ready\"}\n");
        bool accepted=true;
        if(have) switch(command.kind) {
        case BROWSER_START:
        case BROWSER_START_YOUTUBE:
            accepted=command.kind==BROWSER_START?browser_client_start(&s->client):
                browser_client_start_youtube(&s->client);
            pthread_mutex_lock(&s->mutex); ++s->generation; pthread_mutex_unlock(&s->mutex);
            break;
        case BROWSER_SEND: accepted=browser_client_send(&s->client,command.text); break;
        case BROWSER_TEXT: accepted=browser_client_text(&s->client,command.operation,command.text); break;
        case BROWSER_RESET: if(!s->client.active) accepted=browser_client_destroy(&s->client); break;
        }
        uint64_t completed_id=command.id,completed_generation=command.generation;
        memset(&command,0,sizeof(command));
        browser_client_poll(&s->client,now);
        pthread_mutex_lock(&s->mutex);
        if(have) {
            (void)app_post_event(&s->coordinator,(app_event_t){
                accepted?APP_EVENT_OBSERVED:APP_EVENT_FAILED,APP_BROWSER,
                completed_id,completed_generation,0});
            app_step(&s->coordinator,0);
        }
        if(s->stop_id && !s->client.active) {
            (void)app_post_event(&s->coordinator,(app_event_t){APP_EVENT_RELEASED,
                APP_STOP,s->stop_id,s->stop_generation,0});
            app_step(&s->coordinator,0);
            s->stop_id=s->stop_generation=0;
        }
        pthread_mutex_unlock(&s->mutex);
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
    s->shutdown_safe=!s->client.active && browser_client_destroy(&s->client);
    return NULL;
}
browser_session_t *browser_session_create(void)
{
    browser_session_t *s=calloc(1,sizeof(*s));
    if(!s) return NULL;
    app_coordinator_init(&s->coordinator);
    if(pthread_mutex_init(&s->mutex,NULL)) { free(s); return NULL; }
    if(pthread_cond_init(&s->wake,NULL)) { pthread_mutex_destroy(&s->mutex); free(s); return NULL; }
    if(pthread_cond_init(&s->published,NULL)) {
        pthread_cond_destroy(&s->wake); pthread_mutex_destroy(&s->mutex); free(s); return NULL;
    }
    if(pthread_create(&s->thread,NULL,worker,s)) {
        pthread_cond_destroy(&s->published); pthread_cond_destroy(&s->wake);
        pthread_mutex_destroy(&s->mutex); free(s); return NULL;
    }
    s->started=true; return s;
}
static bool submit(browser_session_t *s,browser_command_t command)
{
    if(!s || !s->started) return false;
    pthread_mutex_lock(&s->mutex);
    bool accepted=!s->closing && s->count<BROWSER_COMMAND_CAPACITY;
    if(accepted) {
        uint64_t id=0;
        accepted=app_submit(&s->coordinator,APP_BROWSER,0,0,&id)==APP_ACCEPTED;
        command.id=id; command.generation=s->coordinator.state.generation;
    }
    if(accepted) {
        s->commands[(s->head+s->count)%BROWSER_COMMAND_CAPACITY]=command;
        ++s->count;
        if(s->count>s->high_water) s->high_water=s->count;
        s->snapshot.operation=app_snapshot(&s->coordinator);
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
bool browser_session_open_youtube(browser_session_t *s)
{ return submit(s,(browser_command_t){.kind=BROWSER_START_YOUTUBE}); }
void browser_session_stop(browser_session_t *s,uint32_t now)
{
    if(!s || !s->started) return;
    pthread_mutex_lock(&s->mutex);
    uint64_t id=0;
    if(app_submit(&s->coordinator,APP_STOP,0,0,&id)==APP_ACCEPTED &&
       s->coordinator.priority_kind==APP_STOP) s->stop_pending=true;
    s->snapshot.operation=app_snapshot(&s->coordinator);
    s->now=now;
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
bool browser_session_youtube_frame(browser_session_t *s,uint32_t attempt,browser_snapshot_t *out)
{
    if(!s) return false;
    pthread_mutex_lock(&s->mutex);
    browser_snapshot_t *latest=&s->snapshot;
    bool available=!s->closing && latest->active && !latest->closing && !latest->failed &&
        latest->frame_rgb565 && latest->frame_attempt==attempt && latest->frame &&
        latest->frame!=s->youtube_front && !s->youtube_previous;
    if(available) {
        s->youtube_previous=s->youtube_front;
        s->youtube_front=latest->frame;
        *out=*latest;
    }
    pthread_mutex_unlock(&s->mutex);
    return available;
}

void browser_session_youtube_release_frame(browser_session_t *s,bool detach)
{
    if(!s) return;
    pthread_mutex_lock(&s->mutex);
    s->youtube_previous=NULL;
    if(detach) s->youtube_front=NULL;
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
browser_snapshot_t browser_session_wait_revision(browser_session_t *s,unsigned revision)
{
    browser_snapshot_t snapshot={0};
    if(!s || !s->started) return snapshot;
    pthread_mutex_lock(&s->mutex);
    while(s->snapshot.revision<revision && !s->closing)
        pthread_cond_wait(&s->published,&s->mutex);
    snapshot=s->snapshot;
    pthread_mutex_unlock(&s->mutex);
    return snapshot;
}
bool browser_session_destroy(browser_session_t *s)
{
    if(!s) return false;
    pthread_mutex_lock(&s->mutex);
    s->closing=true; pthread_cond_broadcast(&s->wake);
    pthread_cond_broadcast(&s->published);
    pthread_mutex_unlock(&s->mutex);
    if(!s->joined) {
        if(!radio_thread_reap(s->thread,5000)) return false;
        s->joined=true;
    }
    /* A reaped worker alone cannot certify the browser child's cleanup. */
    if(!s->shutdown_safe) return false;
    pthread_cond_destroy(&s->published); pthread_cond_destroy(&s->wake);
    pthread_mutex_destroy(&s->mutex);
    free(s); return true;
}
