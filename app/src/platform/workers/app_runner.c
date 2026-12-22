#define _GNU_SOURCE
#include "src/platform/workers/app_runner.h"
#include "src/platform/workers/release.h"
#include <string.h>

static void *run(void *argument)
{
    app_runner_t *runner=argument;
    pthread_mutex_lock(&runner->mutex);
    for(;;) {
        app_step(&runner->coordinator,0);
        app_command_t command;
        if(!app_take_command(&runner->coordinator,&command)) {
            if(runner->closing) break;
            pthread_cond_wait(&runner->wake,&runner->mutex);
            continue;
        }
        (void)app_post_event(&runner->coordinator,(app_event_t){
            APP_EVENT_STARTED,command.kind,command.id,command.generation,0});
        app_step(&runner->coordinator,0);
        pthread_mutex_unlock(&runner->mutex);
        uint64_t token=0;
        app_event_kind_t outcome=runner->dispatch(runner->context,&command,&token);
        memset(&command.text,0,sizeof(command.text));
        pthread_mutex_lock(&runner->mutex);
        app_event_t event={outcome,command.kind,command.id,command.generation,token};
        /* The runner is the only event consumer. Drain before publishing a
         * terminal outcome so queue pressure cannot silently lose it. */
        if(!app_post_event(&runner->coordinator,event)) {
            app_step(&runner->coordinator,0);
            (void)app_post_event(&runner->coordinator,event);
        }
        app_step(&runner->coordinator,0);
        if(command.kind==APP_SHUTDOWN) {
            runner->closing=true;
            break;
        }
    }
    runner->exited=true;
    pthread_cond_broadcast(&runner->wake);
    pthread_mutex_unlock(&runner->mutex);
    return NULL;
}

app_submit_result_t app_runner_submit_text(app_runner_t *runner,app_command_kind_t kind,
                                           const char *value,uint64_t *id)
{
    if(!runner || !runner->started) return APP_INVALID;
    pthread_mutex_lock(&runner->mutex);
    app_submit_result_t result=runner->closing?APP_STOPPING:
        app_submit_text(&runner->coordinator,kind,value,id);
    if(result==APP_ACCEPTED) pthread_cond_signal(&runner->wake);
    pthread_mutex_unlock(&runner->mutex);
    return result;
}

bool app_runner_start(app_runner_t *runner,app_dispatch_t dispatch,void *context)
{
    if(!runner || !dispatch) return false;
    memset(runner,0,sizeof(*runner));
    app_coordinator_init(&runner->coordinator);
    runner->dispatch=dispatch;
    runner->context=context;
    if(pthread_mutex_init(&runner->mutex,NULL)) return false;
    if(pthread_cond_init(&runner->wake,NULL)) {
        pthread_mutex_destroy(&runner->mutex);
        return false;
    }
    if(pthread_create(&runner->thread,NULL,run,runner)) {
        pthread_cond_destroy(&runner->wake);
        pthread_mutex_destroy(&runner->mutex);
        return false;
    }
    runner->started=true;
    return true;
}

app_submit_result_t app_runner_submit(app_runner_t *runner,app_command_kind_t kind,
                                      int32_t value,unsigned item,uint64_t *id)
{
    if(!runner || !runner->started) return APP_INVALID;
    pthread_mutex_lock(&runner->mutex);
    app_submit_result_t result=runner->closing?APP_STOPPING:
        app_submit(&runner->coordinator,kind,value,item,id);
    if(result==APP_ACCEPTED) pthread_cond_signal(&runner->wake);
    pthread_mutex_unlock(&runner->mutex);
    return result;
}

bool app_runner_event(app_runner_t *runner,app_event_t event)
{
    if(!runner || !runner->started) return false;
    pthread_mutex_lock(&runner->mutex);
    bool accepted=app_post_event(&runner->coordinator,event);
    if(accepted) pthread_cond_signal(&runner->wake);
    pthread_mutex_unlock(&runner->mutex);
    return accepted;
}

app_snapshot_t app_runner_snapshot(app_runner_t *runner)
{
    app_snapshot_t snapshot={0};
    if(!runner || !runner->started) return snapshot;
    pthread_mutex_lock(&runner->mutex);
    snapshot=app_snapshot(&runner->coordinator);
    pthread_mutex_unlock(&runner->mutex);
    return snapshot;
}

bool app_runner_close(app_runner_t *runner)
{
    if(!runner || !runner->started) return false;
    pthread_mutex_lock(&runner->mutex);
    if(!runner->closing) {
        runner->closing=true;
        (void)app_submit(&runner->coordinator,APP_SHUTDOWN,0,0,NULL);
        pthread_cond_signal(&runner->wake);
    }
    pthread_mutex_unlock(&runner->mutex);
    bool joined=worker_release(&runner->release,runner->thread,5000);
    if(!joined) return false;
    pthread_cond_destroy(&runner->wake);
    pthread_mutex_destroy(&runner->mutex);
    runner->started=false;
    return joined;
}
