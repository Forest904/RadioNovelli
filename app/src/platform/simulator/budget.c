#include "src/platform/simulator/internal.h"

typedef struct {
    pthread_mutex_t mutex;
    pthread_cond_t condition;
    bool entered,release;
} held_ui_worker_t;
static held_ui_worker_t *network_hold;
static bool held_wifi_request(void *context,wifi_action_t action,
                              const wifi_network_t *network,const char *secret)
{
    (void)context; (void)network; (void)secret;
    if(action!=WIFI_SCAN) return true;
    held_ui_worker_t *worker=network_hold;
    pthread_mutex_lock(&worker->mutex);
    worker->entered=true;
    pthread_cond_broadcast(&worker->condition);
    while(!worker->release) pthread_cond_wait(&worker->condition,&worker->mutex);
    pthread_mutex_unlock(&worker->mutex);
    return true;
}
wifi_port_t cellular_wifi_port(cellular_linux_t *cellular)
{ return (wifi_port_t){cellular,held_wifi_request}; }
static bool held_cell_request(void *context,cellular_action_t action,const char *value)
{ (void)context; (void)action; (void)value; return true; }
cellular_port_t cellular_linux_port(cellular_linux_t *cellular)
{ return (cellular_port_t){cellular,held_cell_request}; }
bool cellular_linux_poll(cellular_linux_t *cellular)
{ (void)cellular; return false; }
bool linux_wifi_poll(linux_wifi_t *wifi)
{ (void)wifi; return false; }
bool linux_wifi_autoconnect(linux_wifi_t *wifi)
{ (void)wifi; return true; }
static app_snapshot_t held_network_snapshot(void *context,uint32_t now)
{
    (void)now; return network_runner_snapshot(context).operation;
}
int simulator_ui_intent_test(simulator_t *s)
{
    unsigned stage=0;
    held_ui_worker_t worker={.mutex=PTHREAD_MUTEX_INITIALIZER,
        .condition=PTHREAD_COND_INITIALIZER};
    network_hold=&worker;
    linux_wifi_t wifi={0}; cellular_linux_t cellular={.wifi=&wifi};
    cellular.state.phase=CELL_WIFI; cellular.state.wifi_selected=true;
    network_runner_t runner;
    if(!network_runner_start(&runner,&cellular,&wifi)) return 1;
    if(!network_runner_wifi(&runner,WIFI_SCAN,NULL,NULL)) goto fail;
    pthread_mutex_lock(&worker.mutex);
    while(!worker.entered) pthread_cond_wait(&worker.condition,&worker.mutex);
    pthread_mutex_unlock(&worker.mutex);
    app_runtime_bind_external(&s->application,APP_EXTERNAL_NETWORK,&runner,held_network_snapshot);
    stage=1;
    uint32_t now=lv_tick_get();
    s->mock.release_delay=1000;
    if(!app_runtime_play(&s->application,RADIO_FM,0,now,(app_play_guard_t){0})) goto fail;
    app_runtime_step(&s->application,now+260);
    stage=2;
    if(s->player.status!=PLAYER_PLAYING) goto fail;
    s->view.page=PAGE_RADIO; s->view.dirty=true;
    radio_view_refresh(&s->view);
    stage=3;
    lv_obj_t *mini=lv_obj_get_child(s->view.screen,-2);
    lv_obj_t *stop=mini?lv_obj_get_child(mini,-1):NULL;
    if(!stop || !lv_obj_check_type(stop,&lv_button_class)) goto fail;
    /* This is the actual LVGL simulator_click callback wired by ui_button. */
    lv_obj_send_event(stop,LV_EVENT_CLICKED,NULL);
    stage=4;
    app_runtime_step(&s->application,now+270);
    if(s->player.status!=PLAYER_STOPPING || !s->mock.releasing ||
       !app_snapshot(&s->application.coordinator).external[APP_EXTERNAL_NETWORK].pending) goto fail;
    lv_obj_send_event(stop,LV_EVENT_CLICKED,NULL); /* Repeated Stop remains idempotent. */
    input_key(&s->input,INPUT_POWER_KEY,true,now+271);
    input_key(&s->input,INPUT_POWER_KEY,false,now+272);
    app_runtime_step(&s->application,now+273);
    stage=5;
    if(s->controls.power!=CONTROL_STANDBY) goto fail;
    radio_view_refresh(&s->view);
    input_key(&s->input,INPUT_POWER_KEY,true,now+274);
    input_key(&s->input,INPUT_POWER_KEY,false,now+275);
    app_runtime_step(&s->application,now+276);
    stage=6;
    if(s->controls.power!=CONTROL_AWAKE || s->mock.starts!=1) goto fail;
    app_runtime_step(&s->application,now+1269);
    if(s->player.status!=PLAYER_STOPPING) goto fail;
    app_runtime_step(&s->application,now+1270);
    stage=7;
    if(s->player.status!=PLAYER_STOPPED || s->mock.starts!=1) goto fail;
    if(!app_runtime_play(&s->application,RADIO_FM,0,now+1300,(app_play_guard_t){0})) goto fail;
    app_runtime_step(&s->application,now+1550);
    if(s->player.status!=PLAYER_PLAYING || s->mock.starts!=2) goto fail;
    input_key(&s->input,INPUT_POWER_KEY,true,now+1551);
    input_key(&s->input,INPUT_POWER_KEY,false,now+1552);
    app_runtime_step(&s->application,now+1553);
    stage=8;
    if(s->controls.power!=CONTROL_STANDBY || s->player.status!=PLAYER_STOPPING) goto fail;
    app_runtime_step(&s->application,now+2553);
    radio_view_refresh(&s->view);
    lv_obj_t *cover=lv_obj_get_child(s->view.screen,-1);
    if(!cover) goto fail;
    lv_obj_send_event(cover,LV_EVENT_CLICKED,NULL);
    app_runtime_step(&s->application,now+2554);
    stage=9;
    if(s->controls.power!=CONTROL_AWAKE || s->mock.starts!=2) goto fail;
    pthread_mutex_lock(&worker.mutex);
    worker.release=true; pthread_cond_broadcast(&worker.condition);
    pthread_mutex_unlock(&worker.mutex);
    if(!network_runner_close(&runner)) return 1;
    pthread_cond_destroy(&worker.condition); pthread_mutex_destroy(&worker.mutex);
    network_hold=NULL;
    app_runtime_bind_external(&s->application,APP_EXTERNAL_NETWORK,NULL,NULL);
    puts("UI_INTENT_PASS touch_stop=2 encoder_stop=1 touch_wake=1 encoder_wake=1 wifi_worker_held=1 audio_release_virtual=1 autoplay=0");
    return 0;
fail:
    pthread_mutex_lock(&worker.mutex);
    worker.release=true; pthread_cond_broadcast(&worker.condition);
    pthread_mutex_unlock(&worker.mutex);
    (void)network_runner_close(&runner);
    pthread_cond_destroy(&worker.condition); pthread_mutex_destroy(&worker.mutex);
    network_hold=NULL;
    app_runtime_bind_external(&s->application,APP_EXTERNAL_NETWORK,NULL,NULL);
    fprintf(stderr,"UI_INTENT_FAIL stage=%u player=%u power=%u owned=%u stops=%u starts=%u\n",
        stage,s->player.status,s->controls.power,s->player.owned,s->mock.stops,s->mock.starts);
    return 1;
}

static int compare_u64(const void *left,const void *right)
{
    uint64_t a=*(const uint64_t *)left,b=*(const uint64_t *)right;
    return (a>b)-(a<b);
}

int simulator_r06_budget_test(simulator_t *s)
{
    uint64_t writes_before=simulator_process_write_bytes();
    if(writes_before==UINT64_MAX || simulator_ui_intent_test(s)) return 1;
    s->mock.release_delay=0;
    s->r06_measuring=true;
    uint64_t accept_max=0,stop_max=0,release_max=0;
    static const radio_source_t sources[]={RADIO_FM,RADIO_WEB,RADIO_BROWSER};
    for(unsigned index=0;index<sizeof(sources)/sizeof(sources[0]);++index) {
        radio_source_t source=sources[index];
        unsigned item=source==RADIO_FM?fm_request(94200,0):0;
        uint64_t began=simulator_monotonic_us();
        if(!app_runtime_play(&s->application,source,item,
                             lv_tick_get(),(app_play_guard_t){0})) {
            fprintf(stderr,"R06_BUDGET_FAIL play source=%u state=%u power=%u\n",
                    source,s->player.status,s->controls.power);
            return 1;
        }
        uint64_t elapsed=simulator_monotonic_us()-began;
        if(elapsed>accept_max) accept_max=elapsed;
        simulator_pump(s,300);
        if(s->player.status!=PLAYER_PLAYING || !s->player.owned) {
            fprintf(stderr,"R06_BUDGET_FAIL start source=%u state=%u owned=%u error=%u\n",
                    source,s->player.status,s->player.owned,s->player.error);
            return 1;
        }
        began=simulator_monotonic_us();
        app_runtime_stop(&s->application,lv_tick_get());
        elapsed=simulator_monotonic_us()-began;
        if(elapsed>stop_max) stop_max=elapsed;
        while(s->player.status!=PLAYER_STOPPED && simulator_monotonic_us()-began<1000000u)
            simulator_step(s);
        elapsed=simulator_monotonic_us()-began;
        if(elapsed>release_max) release_max=elapsed;
        if(s->player.status!=PLAYER_STOPPED || s->player.owned) {
            fprintf(stderr,"R06_BUDGET_FAIL stop source=%u state=%u owned=%u\n",
                    source,s->player.status,s->player.owned);
            return 1;
        }
        simulator_pump(s,50); /* Let the coordinator observe confirmed release. */
    }
    simulator_pump(s,1200);
    s->r06_measuring=false;
    uint64_t writes_after=simulator_process_write_bytes();
    struct rusage usage={0};
    if(writes_after==UINT64_MAX || writes_after<writes_before || !s->r06_steps)
        return 1;
    if(getrusage(RUSAGE_SELF,&usage)!=0) return 1;
    uint64_t cpu_us=(uint64_t)(usage.ru_utime.tv_sec+usage.ru_stime.tv_sec)*1000000u+
        (uint64_t)usage.ru_utime.tv_usec+(uint64_t)usage.ru_stime.tv_usec;
    qsort(s->r06_step_us,s->r06_steps,sizeof(s->r06_step_us[0]),compare_u64);
    uint64_t p99=s->r06_step_us[(s->r06_steps*99u+99u)/100u-1u];
    printf("R06_APP_METRICS steps=%u step_p99_us=%llu step_max_us=%llu "
           "accept_max_us=%llu stop_max_us=%llu release_max_us=%llu "
           "process_write_bytes=%llu cpu_us=%llu peak_rss_kib=%ld sources=%u\n",
           s->r06_steps,(unsigned long long)p99,
           (unsigned long long)s->r06_step_max_us,
           (unsigned long long)accept_max,(unsigned long long)stop_max,
           (unsigned long long)release_max,
           (unsigned long long)(writes_after-writes_before),
           (unsigned long long)cpu_us,usage.ru_maxrss,
           (unsigned)(sizeof(sources)/sizeof(sources[0])));
    return 0;
}
