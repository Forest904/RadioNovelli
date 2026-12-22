#define _POSIX_C_SOURCE 200809L
#include "src/platform/connectivity/network_runner.h"
#include "src/application/runtime.h"
#include "src/services/simulation/mock_audio.h"
#include <assert.h>
#include <pthread.h>
#include <stdatomic.h>
#include <string.h>

static pthread_mutex_t hold_mutex=PTHREAD_MUTEX_INITIALIZER;
static pthread_cond_t hold_cond=PTHREAD_COND_INITIALIZER;
static bool held,unblock;
static atomic_uint wifi_calls,cancel_calls;
static void encoder_sink(void *context,input_action_t action,int value,uint32_t now)
{ app_runtime_control(context,action,value,now); }
static app_snapshot_t observed_network(void *context,uint32_t now)
{ (void)now; return network_runner_snapshot(context).operation; }
static bool wifi_request(void *context,wifi_action_t action,const wifi_network_t *network,const char *secret)
{
    (void)context; (void)network; (void)secret;
    atomic_fetch_add(&wifi_calls,1);
    if(action==WIFI_SCAN) {
        pthread_mutex_lock(&hold_mutex);
        held=true; pthread_cond_broadcast(&hold_cond);
        while(!unblock) pthread_cond_wait(&hold_cond,&hold_mutex);
        pthread_mutex_unlock(&hold_mutex);
    }
    return action!=WIFI_SCAN;
}
static bool cell_request(void *context,cellular_action_t action,const char *value)
{
    (void)context; (void)value;
    if(action==CELL_CANCEL) {
        atomic_fetch_add(&cancel_calls,1);
        pthread_mutex_lock(&hold_mutex);
        pthread_cond_broadcast(&hold_cond);
        pthread_mutex_unlock(&hold_mutex);
    }
    return true;
}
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
    pthread_mutex_lock(&hold_mutex);
    while(!held) pthread_cond_wait(&hold_cond,&hold_mutex);
    pthread_mutex_unlock(&hold_mutex);
    /* Network worker stays inside its callback while touch Stop and encoder
     * standby/wake act on a separately held audio release. No wall clock. */
    resource_arbiter_t resources; resources_init(&resources);
    mock_audio_t audio={0}; player_t player;
    player_init(&player,mock_audio_port(&audio));
    player_bind_resources(&player,&resources);
    controls_t controls; controls_init(&controls);
    app_runtime_t app; app_runtime_init(&app,&player,&controls,&resources);
    app_runtime_bind_external(&app,APP_EXTERNAL_NETWORK,&runner,observed_network);
    input_t encoder; input_init(&encoder,encoder_sink,&app);
    audio.release_delay=40;
    assert(app_runtime_play(&app,RADIO_FM,0,10,(app_play_guard_t){0}));
    app_runtime_step(&app,260);
    assert(player.status==PLAYER_PLAYING);
    app_runtime_stop(&app,300); /* Touch Stop. */
    app_runtime_step(&app,301);
    assert(app_snapshot(&app.coordinator).stopping);
    assert(app_snapshot(&app.coordinator).external[APP_EXTERNAL_NETWORK].pending);
    input_key(&encoder,INPUT_POWER_KEY,true,302);
    input_key(&encoder,INPUT_POWER_KEY,false,303);
    app_runtime_step(&app,303);
    assert(controls.power==CONTROL_STANDBY);
    input_key(&encoder,INPUT_POWER_KEY,true,304);
    input_key(&encoder,INPUT_POWER_KEY,false,305);
    app_runtime_step(&app,305);
    assert(controls.power==CONTROL_AWAKE && audio.starts==1);
    assert(!app_runtime_play(&app,RADIO_FM,0,306,(app_play_guard_t){0}));
    app_runtime_step(&app,341);
    assert(!app_snapshot(&app.coordinator).stopping && audio.starts==1);
    for(unsigned n=0;n<NETWORK_COMMAND_CAPACITY;n++)
        assert(network_runner_wifi(&runner,WIFI_STATUS,NULL,NULL));
    assert(!network_runner_wifi(&runner,WIFI_STATUS,NULL,NULL));
    network_snapshot_t pending=network_runner_snapshot(&runner);
    assert(pending.pending && pending.command_high_water==NETWORK_COMMAND_CAPACITY);
    assert(pending.operation.stopping==false);
    assert(pending.operation.command_high_water==APP_COMMAND_CAPACITY);
    assert(network_runner_cell(&runner,CELL_CANCEL,NULL));
    assert(network_runner_cell(&runner,CELL_CANCEL,NULL));
    assert(network_runner_snapshot(&runner).operation.stopping);
    pthread_mutex_lock(&hold_mutex);
    unblock=true; pthread_cond_broadcast(&hold_cond);
    while(!atomic_load(&cancel_calls)) pthread_cond_wait(&hold_cond,&hold_mutex);
    pthread_mutex_unlock(&hold_mutex);
    assert(atomic_load(&cancel_calls)==1);
    assert(atomic_load(&wifi_calls)==1);
    assert(network_runner_close(&runner));
    network_snapshot_t completed=runner.snapshot;
    assert(completed.last_kind==NETWORK_CELL);
    assert(completed.last_accepted);
    assert(completed.id!=0 && completed.generation!=0);
    assert(completed.operation.observed==APP_IDLE);
    assert(!completed.operation.stopping);
    /* The consumer retained an earlier value snapshot while the worker
     * cancelled its full queue. Publication cannot mutate that copy. */
    assert(pending.pending && pending.id==0);
    assert(pending.command_high_water==NETWORK_COMMAND_CAPACITY);
    assert(completed.id!=pending.id);
    return 0;
}
