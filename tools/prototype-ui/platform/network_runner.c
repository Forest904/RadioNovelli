#define _POSIX_C_SOURCE 200809L
#include "platform/network_runner.h"
#include <string.h>
#include <time.h>

static void publish(network_runner_t *r,bool changed,uint64_t id,uint64_t generation,
                    network_command_kind_t kind,bool accepted)
{
    network_snapshot_t next={0};
    next.wifi=r->wifi->state; next.cellular=r->cellular->state;
    next.cellular_running=r->cellular->running;
    next.cellular_owned=r->cellular->owned;
    next.cellular_fault=r->cellular->fault;
    next.wifi_running=r->wifi->running;
    next.wifi_fault=r->wifi->state.fault || r->wifi->cleanup_failed;
    pthread_mutex_lock(&r->mutex);
    next.pending=r->dispatching || r->count>0 || r->cancel_pending;
    bool current=id && generation==r->generation;
    next.last_accepted=current?accepted:r->snapshot.last_accepted;
    next.last_kind=current?kind:r->snapshot.last_kind;
    next.id=current?id:r->snapshot.id;
    next.generation=current?generation:r->snapshot.generation;
    next.command_high_water=r->high_water;
    bool different=changed || memcmp(&next.wifi,&r->snapshot.wifi,sizeof(next.wifi)) ||
        memcmp(&next.cellular,&r->snapshot.cellular,sizeof(next.cellular)) ||
        next.pending!=r->snapshot.pending || next.last_accepted!=r->snapshot.last_accepted ||
        next.id!=r->snapshot.id || next.generation!=r->snapshot.generation ||
        next.last_kind!=r->snapshot.last_kind;
    next.revision=r->snapshot.revision+(different?1:0);
    r->snapshot=next;
    pthread_mutex_unlock(&r->mutex);
}
static void *worker(void *context)
{
    network_runner_t *r=context;
    pthread_mutex_lock(&r->mutex);
    while(!r->closing) {
        network_command_t command={0};
        bool have=false;
        if(r->cancel_pending) {
            command.kind=NETWORK_CELL; command.cell_action=r->cancel_action;
            command.id=r->cancel_id; command.generation=r->cancel_generation;
            r->cancel_pending=false;
            memset(r->commands,0,sizeof(r->commands));
            r->head=r->count=0; have=true;
        } else if(r->count) {
            command=r->commands[r->head];
            memset(&r->commands[r->head],0,sizeof(command));
            r->head=(r->head+1)%NETWORK_COMMAND_CAPACITY;
            --r->count; have=true;
        }
        r->dispatching=have;
        pthread_mutex_unlock(&r->mutex);
        bool accepted=false;
        if(have) switch(command.kind) {
        case NETWORK_WIFI:
            accepted=r->wifi_port.request(r->wifi_port.context,command.wifi_action,
                command.has_network?&command.network:NULL,
                command.has_value?command.value:NULL);
            break;
        case NETWORK_CELL:
            accepted=r->cell_port.request(r->cell_port.context,command.cell_action,
                command.has_value?command.value:NULL);
            break;
        case NETWORK_AUTOCONNECT: accepted=linux_wifi_autoconnect(r->wifi); break;
        }
        uint64_t completed_id=command.id,completed_generation=command.generation;
        network_command_kind_t completed_kind=command.kind;
        memset(&command,0,sizeof(command));
        bool changed=cellular_linux_poll(r->cellular);
        if(!r->cellular->state.wifi_selected) changed=linux_wifi_poll(r->wifi) || changed;
        pthread_mutex_lock(&r->mutex); r->dispatching=false; pthread_mutex_unlock(&r->mutex);
        publish(r,changed,have?completed_id:0,have?completed_generation:0,completed_kind,accepted);
        pthread_mutex_lock(&r->mutex);
        if(!r->closing && !r->count && !r->cancel_pending) {
            struct timespec deadline;
            clock_gettime(CLOCK_REALTIME,&deadline);
            deadline.tv_nsec+=5000000L;
            if(deadline.tv_nsec>=1000000000L) { ++deadline.tv_sec; deadline.tv_nsec-=1000000000L; }
            pthread_cond_timedwait(&r->wake,&r->mutex,&deadline);
        }
    }
    pthread_mutex_unlock(&r->mutex);
    return NULL;
}
bool network_runner_start(network_runner_t *r,cellular_linux_t *cellular,linux_wifi_t *wifi)
{
    if(!r || !cellular || !wifi) return false;
    memset(r,0,sizeof(*r)); r->cellular=cellular; r->wifi=wifi;
    r->wifi_port=cellular_wifi_port(cellular); r->cell_port=cellular_linux_port(cellular);
    r->snapshot.wifi=wifi->state; r->snapshot.cellular=cellular->state;
    if(pthread_mutex_init(&r->mutex,NULL)) return false;
    if(pthread_cond_init(&r->wake,NULL)) { pthread_mutex_destroy(&r->mutex); return false; }
    if(pthread_create(&r->thread,NULL,worker,r)) {
        pthread_cond_destroy(&r->wake); pthread_mutex_destroy(&r->mutex); return false;
    }
    r->started=true; return true;
}
static bool submit(network_runner_t *r,network_command_t command)
{
    if(!r || !r->started) return false;
    pthread_mutex_lock(&r->mutex);
    bool accepted=!r->closing && r->count<NETWORK_COMMAND_CAPACITY;
    if(accepted) {
        command.id=++r->next_id; command.generation=++r->generation;
        r->commands[(r->head+r->count)%NETWORK_COMMAND_CAPACITY]=command;
        ++r->count; if(r->count>r->high_water) r->high_water=r->count;
        r->snapshot.pending=true; r->snapshot.command_high_water=r->high_water;
        ++r->snapshot.revision;
        pthread_cond_signal(&r->wake);
    }
    pthread_mutex_unlock(&r->mutex);
    memset(&command,0,sizeof(command));
    return accepted;
}
bool network_runner_wifi(network_runner_t *r,wifi_action_t action,
                         const wifi_network_t *network,const char *value)
{
    if(action>WIFI_STATUS || (value && strlen(value)>=WIFI_SECRET_SIZE)) return false;
    network_command_t command={.kind=NETWORK_WIFI,.wifi_action=action,
        .has_network=network!=NULL,.has_value=value!=NULL};
    if(network) command.network=*network;
    if(value) strcpy(command.value,value);
    bool okay=submit(r,command);
    memset(command.value,0,sizeof(command.value)); return okay;
}
bool network_runner_cell(network_runner_t *r,cellular_action_t action,const char *value)
{
    if(action>CELL_REFRESH || (value && strlen(value)>=WIFI_SECRET_SIZE)) return false;
    if(action==CELL_CANCEL || action==CELL_DISABLE) {
        if(!r || !r->started) return false;
        pthread_mutex_lock(&r->mutex);
        bool accepted=!r->closing;
        if(accepted) {
            if(!r->cancel_pending) {
                r->cancel_id=++r->next_id; r->cancel_generation=++r->generation;
            }
            r->cancel_pending=true; r->cancel_action=action;
            r->snapshot.pending=true; ++r->snapshot.revision; pthread_cond_signal(&r->wake); }
        pthread_mutex_unlock(&r->mutex); return accepted;
    }
    network_command_t command={.kind=NETWORK_CELL,.cell_action=action,.has_value=value!=NULL};
    if(value) strcpy(command.value,value);
    bool okay=submit(r,command);
    memset(command.value,0,sizeof(command.value)); return okay;
}
bool network_runner_autoconnect(network_runner_t *r)
{ return submit(r,(network_command_t){.kind=NETWORK_AUTOCONNECT}); }
network_snapshot_t network_runner_snapshot(network_runner_t *r)
{
    network_snapshot_t state={0};
    if(!r || !r->started) return state;
    pthread_mutex_lock(&r->mutex); state=r->snapshot; pthread_mutex_unlock(&r->mutex);
    return state;
}
bool network_runner_close(network_runner_t *r)
{
    if(!r || !r->started) return false;
    pthread_mutex_lock(&r->mutex);
    r->closing=true; pthread_cond_broadcast(&r->wake);
    pthread_mutex_unlock(&r->mutex);
    bool okay=pthread_join(r->thread,NULL)==0;
    memset(r->commands,0,sizeof(r->commands));
    pthread_cond_destroy(&r->wake); pthread_mutex_destroy(&r->mutex);
    r->started=false; return okay;
}
