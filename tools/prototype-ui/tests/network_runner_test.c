#define _POSIX_C_SOURCE 200809L
#include "platform/network_runner.h"
#include <assert.h>
#include <stdatomic.h>
#include <string.h>
#include <time.h>

static atomic_bool held,unblock;
static atomic_uint wifi_calls,cancel_calls;
static bool wifi_request(void *context,wifi_action_t action,const wifi_network_t *network,const char *secret)
{
    (void)context; (void)network; (void)secret;
    atomic_fetch_add(&wifi_calls,1);
    if(action==WIFI_SCAN) {
        atomic_store(&held,true);
        while(!atomic_load(&unblock)) {
            struct timespec pause={0,1000000}; nanosleep(&pause,NULL);
        }
    }
    return action!=WIFI_SCAN;
}
static bool cell_request(void *context,cellular_action_t action,const char *value)
{ (void)context; (void)value; if(action==CELL_CANCEL) atomic_fetch_add(&cancel_calls,1); return true; }
wifi_port_t cellular_wifi_port(cellular_linux_t *c)
{ return (wifi_port_t){c,wifi_request}; }
cellular_port_t cellular_linux_port(cellular_linux_t *c)
{ return (cellular_port_t){c,cell_request}; }
bool cellular_linux_poll(cellular_linux_t *c)
{ (void)c; return false; }
bool linux_wifi_poll(linux_wifi_t *w)
{ (void)w; return false; }
bool linux_wifi_autoconnect(linux_wifi_t *w)
{ (void)w; return true; }
int main(void)
{
    linux_wifi_t wifi={0}; cellular_linux_t cell={.wifi=&wifi};
    cell.state.phase=CELL_WIFI; cell.state.wifi_selected=true;
    network_runner_t runner;
    assert(network_runner_start(&runner,&cell,&wifi));
    assert(network_runner_wifi(&runner,WIFI_SCAN,NULL,NULL));
    for(unsigned n=0;n<1000 && !atomic_load(&held);++n) {
        struct timespec pause={0,1000000}; nanosleep(&pause,NULL);
    }
    assert(atomic_load(&held));
    for(unsigned n=0;n<NETWORK_COMMAND_CAPACITY;n++)
        assert(network_runner_wifi(&runner,WIFI_STATUS,NULL,NULL));
    assert(!network_runner_wifi(&runner,WIFI_STATUS,NULL,NULL));
    network_snapshot_t pending=network_runner_snapshot(&runner);
    assert(pending.pending && pending.command_high_water==NETWORK_COMMAND_CAPACITY);
    assert(network_runner_cell(&runner,CELL_CANCEL,NULL));
    atomic_store(&unblock,true);
    for(unsigned n=0;n<1000 && !atomic_load(&cancel_calls);++n) {
        struct timespec pause={0,1000000}; nanosleep(&pause,NULL);
    }
    assert(atomic_load(&cancel_calls)==1);
    assert(atomic_load(&wifi_calls)==1);
    network_snapshot_t completed={0};
    for(unsigned n=0;n<1000;n++) {
        completed=network_runner_snapshot(&runner);
        if(completed.last_kind==NETWORK_CELL) break;
        struct timespec pause={0,1000000}; nanosleep(&pause,NULL);
    }
    assert(completed.last_kind==NETWORK_CELL);
    assert(completed.last_accepted);
    assert(completed.id!=0 && completed.generation!=0);
    assert(network_runner_close(&runner));
    return 0;
}
