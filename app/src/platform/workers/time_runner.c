#include "src/platform/workers/time_runner.h"
#include "src/services/media/web_decode.h"
#include <stdio.h>
#include <string.h>

static app_event_kind_t dispatch(void *context,const app_command_t *command,
                                  uint64_t *token)
{
    (void)token;
    time_runner_t *runner=context;
    time_status_t result;
    bool okay=true;
    switch(command->kind) {
    case APP_TIME_SET: okay=time_set_local(command->text,&result); break;
    case APP_TIME_ATTEST:
        okay=time_manual_ready() && web_attest_time_current()==0;
        time_manual_attested(okay);
        time_status_read(&result);
        printf("UI_TIME_ATTEST rtc_os_match=%u https_trusted=%u\n",okay,okay);
        break;
    case APP_TIME_NETWORK:
        okay=time_network_start();
        time_status_read(&result);
        printf("UI_TIME_NETWORK started=%u\n",okay);
        break;
    case APP_TIME_ZONE:
        time_set_timezone(command->item);
        time_status_read(&result);
        break;
    case APP_TIME_FINISH:
        okay=time_manual_ready() && web_attest_network_time_current()==0;
        time_network_finished(okay);
        time_status_read(&result);
        printf("UI_TIME_NETWORK result=%s rtc_os_match=%u https_trusted=%u\n",
               okay?"success":"failed",okay,okay);
        break;
    case APP_TIME_READ: time_status_read(&result); break;
    case APP_SHUTDOWN: return APP_EVENT_RELEASED;
    default: return APP_EVENT_FAILED;
    }
    pthread_mutex_lock(&runner->mutex);
    runner->status=result;
    ++runner->revision;
    pthread_mutex_unlock(&runner->mutex);
    return okay?APP_EVENT_OBSERVED:APP_EVENT_FAILED;
}

bool time_runner_start(time_runner_t *runner,const time_status_t *initial)
{
    if(!runner || !initial) return false;
    memset(runner,0,sizeof(*runner));
    runner->status=*initial;
    if(pthread_mutex_init(&runner->mutex,NULL)) return false;
    if(!app_runner_start(&runner->runner,dispatch,runner)) {
        pthread_mutex_destroy(&runner->mutex);
        return false;
    }
    runner->started=true;
    return true;
}

app_submit_result_t time_runner_submit(time_runner_t *runner,app_command_kind_t kind,
                                       unsigned value)
{
    if(!runner || !runner->started) return APP_INVALID;
    if(kind!=APP_TIME_READ && kind!=APP_TIME_ATTEST && kind!=APP_TIME_NETWORK &&
       kind!=APP_TIME_ZONE && kind!=APP_TIME_FINISH) return APP_INVALID;
    if(kind==APP_TIME_ZONE && value>1) return APP_INVALID;
    return app_runner_submit(&runner->runner,kind,0,value,NULL);
}

app_submit_result_t time_runner_set(time_runner_t *runner,const char *value)
{
    if(!runner || !runner->started) return APP_INVALID;
    return app_runner_submit_text(&runner->runner,APP_TIME_SET,value,NULL);
}

time_runner_snapshot_t time_runner_snapshot(time_runner_t *runner)
{
    time_runner_snapshot_t snapshot={0};
    if(!runner || !runner->started) return snapshot;
    pthread_mutex_lock(&runner->mutex);
    snapshot.status=runner->status;
    snapshot.revision=runner->revision;
    pthread_mutex_unlock(&runner->mutex);
    snapshot.operation=app_runner_snapshot(&runner->runner);
    return snapshot;
}

bool time_runner_close(time_runner_t *runner)
{
    if(!runner || !runner->started) return false;
    bool okay=app_runner_close(&runner->runner);
    if(!okay) return false; /* The worker can still access this mutex. */
    pthread_mutex_destroy(&runner->mutex);
    runner->started=false;
    return okay;
}
