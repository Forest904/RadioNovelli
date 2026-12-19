#include "core/player.h"
#include "application/runtime.h"
#include "core/fm_request.h"
#include "services/mock_audio.h"
#include "services/mock_catalog.h"
#include "services/mock_bluetooth.h"
#include "services/sd_catalog.h"
#include "services/connected_client.h"
#include "services/support_report.h"
#include "platform/bluetooth_worker.h"
#include "camera/client.h"
#include "ui/view.h"
#include "platform/sdl_controls.h"
#include "platform/network_runner.h"
#include "lvgl.h"
#include <SDL.h>
#include <stdatomic.h>
#include <signal.h>
#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <sys/resource.h>

static atomic_bool quit_requested;
static bool diagnostic_time_submit(void *context,app_command_kind_t kind,
                                    unsigned argument,const char *text)
{ (void)context; (void)kind; (void)argument; (void)text; return true; }
static time_status_t diagnostic_time_snapshot(void *context)
{ (void)context; return (time_status_t){0}; }
typedef struct {
    lv_display_t *display;
    SDL_Renderer *renderer;
    uint32_t window_id;
    mock_audio_t mock;
    player_t player;
    resource_arbiter_t resources;
    controls_t controls;
    app_runtime_t application;
    input_t input;
    sdl_controls_t keys;
    radio_view_t view;
    web_catalog_t web;
    bluetooth_t bluetooth;
    mock_bluetooth_t bluetooth_mock;
    bool bluetooth_started;
    bool r06_measuring;
    uint64_t r06_step_us[2048];
    unsigned r06_steps;
    uint64_t r06_step_max_us;
} simulator_t;

static uint64_t monotonic_us(void)
{
    struct timespec now={0};
    clock_gettime(CLOCK_MONOTONIC,&now);
    return (uint64_t)now.tv_sec*1000000u+(uint64_t)now.tv_nsec/1000u;
}

static uint64_t process_write_bytes(void)
{
#ifdef __linux__
    FILE *io=fopen("/proc/self/io","r");
    if(!io) return UINT64_MAX;
    char line[128];
    uint64_t bytes=UINT64_MAX;
    while(fgets(line,sizeof(line),io)) {
        unsigned long long value;
        if(sscanf(line,"write_bytes: %llu",&value)==1) {
            bytes=(uint64_t)value;
            break;
        }
    }
    fclose(io);
    return bytes;
#else
    return UINT64_MAX;
#endif
}

static int event_filter(void *context, SDL_Event *event)
{
    simulator_t *sim=context;
    /* Keep LVGL objects alive until the owner performs orderly cleanup. */
    if(event->type == SDL_QUIT ||
       (event->type == SDL_WINDOWEVENT && event->window.event == SDL_WINDOWEVENT_CLOSE)) {
        atomic_store(&quit_requested, true);
        return 0;
    }
    return !sdl_controls_event(&sim->keys,event);
}

static void step(simulator_t *sim)
{
    uint64_t began=sim->r06_measuring?monotonic_us():0;
    lv_timer_handler();
    sdl_controls_poll(&sim->keys);
    input_tick(&sim->input,lv_tick_get());
    radio_view_publish_navigation(&sim->view);
    app_runtime_step(&sim->application,lv_tick_get());
    if(sim->bluetooth_started && bluetooth_poll(&sim->bluetooth) &&
       sim->view.page==PAGE_DETAIL && sim->view.detail==4) sim->view.dirty=true;
    if(sim->bluetooth_started)
        radio_view_network_state(&sim->view,NULL,NULL,&sim->bluetooth.state);
    app_runtime_browser_flow_step(&sim->application,radio_view_browser_environment(&sim->view),lv_tick_get());
    radio_view_refresh(&sim->view);
    if(sim->r06_measuring) {
        uint64_t elapsed=monotonic_us()-began;
        if(sim->r06_steps<sizeof(sim->r06_step_us)/sizeof(sim->r06_step_us[0]))
            sim->r06_step_us[sim->r06_steps++]=elapsed;
        if(elapsed>sim->r06_step_max_us) sim->r06_step_max_us=elapsed;
    }
    SDL_Delay(5);
}

static void pump(simulator_t *sim, uint32_t milliseconds)
{
    uint32_t start=SDL_GetTicks();
    do { step(sim); }
    while(!atomic_load(&quit_requested) && SDL_GetTicks()-start < milliseconds);
}

static bool capture(simulator_t *sim, const char *directory, const char *name)
{
    char path[1024];
    if(snprintf(path,sizeof(path),"%s/%s.bmp",directory,name) >= (int)sizeof(path)) return false;
    /* The SDL backbuffer is undefined after RenderPresent. Use LVGL's
     * supported snapshot API to capture the same software-rendered tree. */
    lv_draw_buf_t *pixels=lv_snapshot_take(sim->view.form.root?sim->view.form.root:sim->view.screen,LV_COLOR_FORMAT_RGB565);
    if(!pixels) return false;
    SDL_Surface *surface=SDL_CreateRGBSurfaceWithFormatFrom(pixels->data,
        (int)pixels->header.w,(int)pixels->header.h,16,
        (int)pixels->header.stride,SDL_PIXELFORMAT_RGB565);
    bool ok=surface && SDL_SaveBMP(surface,path)==0;
    if(surface) SDL_FreeSurface(surface);
    lv_draw_buf_destroy(pixels);
    return ok;
}

static void pointer_event(simulator_t *sim, uint32_t type, int x, int y)
{
    SDL_Event event={0};
    event.type=type;
    event.button.windowID=sim->window_id;
    event.button.button=SDL_BUTTON_LEFT;
    event.button.state=type==SDL_MOUSEBUTTONDOWN?SDL_PRESSED:SDL_RELEASED;
    event.button.x=x;
    event.button.y=y;
    if(SDL_PushEvent(&event)<0) atomic_store(&quit_requested,true);
}

static void click(simulator_t *sim, int x, int y)
{
    pointer_event(sim,SDL_MOUSEBUTTONDOWN,x,y);
    pump(sim,35);
    pointer_event(sim,SDL_MOUSEBUTTONUP,x,y);
    pump(sim,35);
}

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
static int ui_intent_test(simulator_t *s)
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
    /* This is the actual LVGL click callback wired by ui_button. */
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

static int r06_budget_test(simulator_t *s)
{
    uint64_t writes_before=process_write_bytes();
    if(writes_before==UINT64_MAX || ui_intent_test(s)) return 1;
    s->mock.release_delay=0;
    s->r06_measuring=true;
    uint64_t accept_max=0,stop_max=0,release_max=0;
    static const radio_source_t sources[]={RADIO_FM,RADIO_WEB,RADIO_BROWSER};
    for(unsigned index=0;index<sizeof(sources)/sizeof(sources[0]);++index) {
        radio_source_t source=sources[index];
        unsigned item=source==RADIO_FM?fm_request(94200,0):0;
        uint64_t began=monotonic_us();
        if(!app_runtime_play(&s->application,source,item,
                             lv_tick_get(),(app_play_guard_t){0})) {
            fprintf(stderr,"R06_BUDGET_FAIL play source=%u state=%u power=%u\n",
                    source,s->player.status,s->controls.power);
            return 1;
        }
        uint64_t elapsed=monotonic_us()-began;
        if(elapsed>accept_max) accept_max=elapsed;
        pump(s,300);
        if(s->player.status!=PLAYER_PLAYING || !s->player.owned) {
            fprintf(stderr,"R06_BUDGET_FAIL start source=%u state=%u owned=%u error=%u\n",
                    source,s->player.status,s->player.owned,s->player.error);
            return 1;
        }
        began=monotonic_us();
        app_runtime_stop(&s->application,lv_tick_get());
        elapsed=monotonic_us()-began;
        if(elapsed>stop_max) stop_max=elapsed;
        while(s->player.status!=PLAYER_STOPPED && monotonic_us()-began<1000000u)
            step(s);
        elapsed=monotonic_us()-began;
        if(elapsed>release_max) release_max=elapsed;
        if(s->player.status!=PLAYER_STOPPED || s->player.owned) {
            fprintf(stderr,"R06_BUDGET_FAIL stop source=%u state=%u owned=%u\n",
                    source,s->player.status,s->player.owned);
            return 1;
        }
        pump(s,50); /* Let the coordinator observe confirmed release. */
    }
    pump(s,1200);
    s->r06_measuring=false;
    uint64_t writes_after=process_write_bytes();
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

static lv_obj_t *find_label(lv_obj_t *parent,const char *text)
{
    if(lv_obj_check_type(parent,&lv_label_class) && !strcmp(lv_label_get_text(parent),text))
        return parent;
    for(unsigned i=0;i<lv_obj_get_child_count(parent);++i) {
        lv_obj_t *found=find_label(lv_obj_get_child(parent,(int32_t)i),text);
        if(found) return found;
    }
    return NULL;
}
static bool record_update(void *context,update_action_t action,const char *version)
{
    update_action_t *request=context;
    if(action!=UPDATE_CHECK && strcmp(version,"connected-12")) return false;
    *request=action;
    return true;
}

static bool labels_fit(lv_obj_t *parent)
{
    lv_area_t bounds;
    lv_obj_get_coords(parent,&bounds);
    for(unsigned i=0;i<lv_obj_get_child_count(parent);++i) {
        lv_obj_t *child=lv_obj_get_child(parent,(int32_t)i);
        if(lv_obj_check_type(child,&lv_label_class)) {
            lv_area_t box;
            lv_obj_get_coords(child,&box);
            if(box.x1<bounds.x1 || box.x2>bounds.x2 || box.y1<bounds.y1 || box.y2>bounds.y2) {
                fprintf(stderr,"Clipped label: %s\n",lv_label_get_text(child));
                return false;
            }
        }
        if(!labels_fit(child)) return false;
    }
    return true;
}
static void key(simulator_t *sim, SDL_Keycode code, bool down)
{
    SDL_Event event={0};
    event.type=down?SDL_KEYDOWN:SDL_KEYUP;
    event.key.windowID=sim->window_id;
    event.key.keysym.sym=code;
    SDL_PushEvent(&event);
    pump(sim,30);
}

typedef struct { unsigned calls; wifi_action_t action; char password[WIFI_SECRET_SIZE]; wifi_network_t network; } wifi_fixture_t;
typedef struct { unsigned calls; bt_action_t action; char path[128]; } bt_fixture_t;
static bool bt_request_fixture(void *context,bt_action_t action,const char *path)
{ bt_fixture_t *f=context; f->calls++; f->action=action; snprintf(f->path,sizeof(f->path),"%s",path?path:""); return true; }
static bool wifi_request_fixture(void *context,wifi_action_t action,const wifi_network_t *network,const char *password)
{
    if(action==WIFI_CONNECT && !password && network &&
       network->security!=WIFI_OPEN && network->security!=WIFI_OWE) return false;
    wifi_fixture_t *f=context; ++f->calls; f->action=action;
    if(network) f->network=*network;
    if(password) snprintf(f->password,sizeof(f->password),"%s",password);
    return true;
}
static void drag(simulator_t *sim,int x,int from,int to)
{
    pointer_event(sim,SDL_MOUSEBUTTONDOWN,x,from); pump(sim,40);
    int step=from<to?6:-6;
    for(int y=from;step>0?y<to:y>to;y+=step) {
        SDL_Event event={0}; event.type=SDL_MOUSEMOTION;
        event.motion.windowID=sim->window_id;
        event.motion.state=SDL_BUTTON_LMASK;
        event.motion.x=x; event.motion.y=y;
        SDL_PushEvent(&event); pump(sim,12);
    }
    pointer_event(sim,SDL_MOUSEBUTTONUP,x,to); pump(sim,80);
}
static bool directory_fixture_request(void *context,const web_directory_query_t *query)
{
    radio_view_t *view=context;
    view->directory_page.query=*query;
    return false;
}
static void directory_fixture_play(void *context,const web_directory_station_t *station)
{
    web_directory_station_t *chosen=context;
    *chosen=*station;
}

static int self_test(simulator_t *s, const char *directory)
{
    unsigned checks=0;
#define CHECK(condition) do { ++checks; if(!(condition)) { fprintf(stderr,"FAIL check %u line %d: %s\n",checks,__LINE__,#condition); return 1; } } while(0)
    pump(s,60);
    CHECK(s->view.page==PAGE_HOME && s->player.status==PLAYER_STOPPED && s->mock.starts==0);
    CHECK(labels_fit(s->view.screen));
    CHECK(capture(s,directory,"u04-home"));
    s->view.page=PAGE_DETAIL; s->view.detail=0;
    for(unsigned state=UI_SAVE_UNCHANGED;state<=UI_SAVE_UNCONFIRMED;++state) {
        s->view.save_state=(ui_save_state_t)state;
        s->view.dirty=true; pump(s,30);
        CHECK(labels_fit(s->view.screen));
    }
    s->view.save_state=UI_SAVE_UNCHANGED;
    s->view.page=PAGE_HOME; s->view.dirty=true; pump(s,30);
    cellular_state_t cellular={.phase=CELL_PIN,.message="SIM: inserire il PIN (un solo tentativo)"};
    radio_view_network_state(&s->view,&cellular,NULL,NULL); s->view.page=PAGE_DETAIL; s->view.detail=8; s->view.dirty=true;
    pump(s,30); CHECK(labels_fit(s->view.screen));
    CHECK(capture(s,directory,"v1-cellular-pin"));
    click(s,800,290); /* PIN form must be masked, never a Wi-Fi password form. */
    CHECK(s->view.form.root && s->view.form.model.kind==FORM_PIN);
    CHECK(lv_textarea_get_password_mode(s->view.form.field)); ui_form_close(&s->view.form);
    cellular.phase=CELL_ONLINE;
    radio_view_network_state(&s->view,&cellular,NULL,NULL); pump(s,30);
    radio_view_network_state(&s->view,&cellular,NULL,NULL);
    CHECK(!s->view.dirty);
    s->view.page=PAGE_SETTINGS; s->view.dirty=true; pump(s,30);
    lv_obj_t *lte_button=lv_obj_get_child(s->view.settings_list,9);
    CHECK(lte_button && strstr(lv_label_get_text(lv_obj_get_child(lte_button,0)),"Connesso"));
    cellular.phase=CELL_WIFI; cellular.wifi_selected=true;
    radio_view_network_state(&s->view,&cellular,NULL,NULL); pump(s,30);
    lte_button=lv_obj_get_child(s->view.settings_list,9);
    CHECK(lte_button && strstr(lv_label_get_text(lv_obj_get_child(lte_button,0)),"Non connesso"));
    radio_view_network_state(&s->view,NULL,NULL,NULL); s->view.page=PAGE_HOME; s->view.dirty=true; pump(s,30);
    /* Exercise the reusable component independently of mock audio fixtures. */
    lv_obj_t *catalog_host=lv_obj_create(lv_layer_top());
    lv_obj_set_size(catalog_host,1024,600);
    lv_obj_set_style_pad_all(catalog_host,0,0);
    carousel_t catalog_probe;
    const radio_collection_t empty={NULL,0};
    carousel_create(&catalog_probe,catalog_host,&empty,0,-1,NULL,NULL,NULL,NULL,NULL);
    carousel_focus(&catalog_probe,99);
    CHECK(catalog_probe.focus==0);
    lv_obj_clean(catalog_host);
    radio_item_t many[80];
    for(unsigned i=0;i<80;++i) many[i]=(radio_item_t){.title="Una stazione con un nome particolarmente lungo da leggere per intero"};
    radio_collection_t long_catalog={many,80};
    carousel_create(&catalog_probe,catalog_host,&long_catalog,79,-1,NULL,NULL,NULL,NULL,NULL);
    lv_obj_update_layout(catalog_host);
    CHECK(catalog_probe.focus==79);
    CHECK(labels_fit(catalog_probe.track));
    CHECK(abs(lv_obj_get_scroll_x(catalog_probe.track)-79*332)<=1);
    carousel_focus(&catalog_probe,999);
    CHECK(catalog_probe.focus==79);
    carousel_focus(&catalog_probe,0);
    CHECK(lv_obj_get_scroll_x(catalog_probe.track)==0);
    /* A background scan may publish another station before the UI rebuilds.
     * Scroll callbacks must use the number of cards actually rendered. */
    lv_obj_clean(catalog_host);
    long_catalog.count=30;
    carousel_create(&catalog_probe,catalog_host,&long_catalog,0,-1,NULL,NULL,NULL,NULL,NULL);
    long_catalog.count=31;
    lv_obj_scroll_to_x(catalog_probe.track,29*332,LV_ANIM_OFF);
    lv_obj_send_event(catalog_probe.track,LV_EVENT_SCROLL_END,NULL);
    CHECK(catalog_probe.rendered_count==30 && catalog_probe.focus==29);
    lv_obj_delete(catalog_host);

    click(s,890,564);
    click(s,300,286); /* Wi-Fi settings row. */
    CHECK(s->view.page==PAGE_DETAIL && s->view.detail==3);
    click(s,260,300);
    CHECK(s->view.form.root && s->view.form.model.active);
    CHECK(lv_textarea_get_password_mode(s->view.form.field));
    CHECK(strcmp(lv_textarea_get_text(s->view.form.field),"")==0);
    CHECK(capture(s,directory,"u08-keyboard"));
    /* Enter a character through the actual pointer/keyboard path. */
    click(s,140,250);
    CHECK(strlen(lv_textarea_get_text(s->view.form.field))>0);
    pointer_event(s,SDL_MOUSEBUTTONDOWN,900,106); pump(s,40);
    CHECK(!lv_textarea_get_password_mode(s->view.form.field));
    pointer_event(s,SDL_MOUSEBUTTONUP,900,106); pump(s,40);
    CHECK(lv_textarea_get_password_mode(s->view.form.field));
    click(s,900,34);
    CHECK(!s->view.form.root && !s->view.password_tested);
    for(size_t i=0;i<sizeof(s->view.form.model);++i)
        CHECK(((unsigned char *)&s->view.form.model)[i]==0);
    click(s,260,300);
    lv_obj_t *keyboard=lv_obj_get_child(s->view.form.root,-1);
    lv_obj_send_event(keyboard,LV_EVENT_READY,NULL);
    CHECK(s->view.form.root && !s->view.password_tested);
    CHECK(strlen(lv_label_get_text(s->view.form.error))>0);
    lv_textarea_set_text(s->view.form.field,"U08-test-only");
    lv_obj_send_event(keyboard,LV_EVENT_READY,NULL); pump(s,40);
    CHECK(!s->view.form.root && s->view.password_tested);
    click(s,260,300);
    key(s,SDLK_SPACE,true); key(s,SDLK_SPACE,false);
    CHECK(!s->view.form.root && s->controls.power==CONTROL_STANDBY);
    click(s,500,300);
    click(s,110,564);
    CHECK(s->view.page==PAGE_HOME && s->mock.starts==0);

    click(s,110,348); /* Home -> FM shortcut, through the SDL input driver. */
    CHECK(s->view.page==PAGE_RADIO && s->view.radio_tab==RADIO_FM && s->mock.starts==0);
    click(s,500,240);
    CHECK(s->player.status==PLAYER_STARTING);
    click(s,646,566); /* Browse Music while the FM request is pending. */
    CHECK(s->view.page==PAGE_MUSIC && s->player.source==RADIO_FM);
    pump(s,300);
    CHECK(s->player.status==PLAYER_PLAYING && s->player.source==RADIO_FM);
    CHECK(labels_fit(s->view.screen));
    CHECK(capture(s,directory,"u04-music-browsing"));
    click(s,400,498);
    CHECK(s->view.page==PAGE_RADIO && s->view.radio_tab==RADIO_FM);
    CHECK(capture(s,directory,"u04-fm"));
    unsigned drag_starts=s->mock.starts;
    lv_obj_t *drag_track=s->view.carousel.track;
    pointer_event(s,SDL_MOUSEBUTTONDOWN,620,240); pump(s,35);
    for(int x=600;x>=260;x-=20) {
        SDL_Event motion={0}; motion.type=SDL_MOUSEMOTION;
        motion.motion.windowID=s->window_id;
        motion.motion.state=SDL_BUTTON_LMASK;
        motion.motion.x=x; motion.motion.y=240;
        SDL_PushEvent(&motion); pump(s,20);
        if(x==440) { ++s->player.revision; pump(s,30); }
        CHECK(s->view.carousel.track==drag_track);
    }
    pointer_event(s,SDL_MOUSEBUTTONUP,260,240); pump(s,650);
    CHECK(s->mock.starts==drag_starts && s->player.item==0);
    CHECK(s->view.focus[RADIO_FM]>0);
    CHECK(capture(s,directory,"u09-explore-while-playing"));
    unsigned retained_focus=s->view.focus[RADIO_FM];
    click(s,246,104); /* DAB must not change audio or FM focus. */
    click(s,95,104);
    CHECK(s->view.focus[RADIO_FM]==retained_focus);
    CHECK(s->mock.starts==drag_starts && s->player.item==0);

    /* Slider changes are a draft until release; release chooses a station
     * within 0.5 MHz without inventing an RDS name. */
    unsigned fm_starts=s->mock.starts;
    CHECK(s->view.fm_slider);
    lv_slider_set_value(s->view.fm_slider,(98600-FM_MIN_KHZ)/FM_STEP_KHZ,LV_ANIM_OFF);
    lv_obj_send_event(s->view.fm_slider,LV_EVENT_VALUE_CHANGED,NULL);
    CHECK(s->view.fm_draft==98600 && s->mock.starts==fm_starts);
    lv_obj_send_event(s->view.fm_slider,LV_EVENT_RELEASED,NULL);
    CHECK(s->player.status==PLAYER_STARTING);
    CHECK(s->mock.starts==fm_starts+1);
    pump(s,300);
    CHECK(s->player.fm_frequency==98700);
    CHECK(labels_fit(s->view.screen));
    CHECK(capture(s,directory,"u11-fm-controls"));
    /* Read the actual LVGL label on the tuned card with and without live PS. */
    const radio_catalog_t *original_catalog=s->view.catalog;
    radio_catalog_t named_catalog=*original_catalog;
    const radio_item_t stations[]={{"FM 87,60","87,60 MHz",87600},
                                   {"Nome salvato","98,70 MHz",98700}};
    named_catalog.sources[RADIO_FM]=(radio_collection_t){stations,2};
    fm_rds_t live_ps={.valid=true,.frequency=98700,.name="PS LIVE"};
    s->view.catalog=&named_catalog;
    s->view.fm_real=true;
    s->view.fm_rds=&live_ps;
    for(unsigned pass=0;pass<3;++pass) {
        s->view.dirty=true; pump(s,40);
        const char *expected=pass==0?"PS LIVE":"Nome salvato";
        lv_obj_t *card=lv_obj_get_child(s->view.carousel.track,1);
        CHECK(card && !strcmp(lv_label_get_text(lv_obj_get_child(card,0)),expected));
        card=lv_obj_get_child(s->view.carousel.track,0);
        CHECK(card && !strcmp(lv_label_get_text(lv_obj_get_child(card,0)),"FM 87,60"));
        lv_obj_t *mini=lv_obj_get_child(s->view.screen,-2); /* Above the navigation bar. */
        lv_obj_t *now_playing=lv_obj_get_child(lv_obj_get_child(mini,0),0);
        CHECK(now_playing && strstr(lv_label_get_text(now_playing),expected));
        if(pass==2) CHECK(capture(s,directory,"fm-catalog-cached-name"));
        live_ps.frequency=87600;
        if(pass==1) live_ps.valid=false;
    }
    s->view.fm_rds=NULL;
    s->view.catalog=original_catalog;
    s->view.fm_real=false;
    s->view.dirty=true; pump(s,40);
    click(s,960,498); pump(s,300);
    CHECK(s->player.status==PLAYER_STOPPED);
    /* Restore the fixture expected by the existing navigation regression. */
    radio_view_input(&s->view,INPUT_NAVIGATE,-100,lv_tick_get()); pump(s,40);
    click(s,500,240); pump(s,300);
    drag_starts=s->mock.starts;

    radio_view_input(&s->view,INPUT_NAVIGATE,-100,lv_tick_get()); pump(s,40);
    CHECK(s->view.focus[RADIO_FM]==0 && s->mock.starts==drag_starts);

    unsigned starts=s->mock.starts;
    click(s,246,104);
    CHECK(s->view.radio_tab==RADIO_DAB && s->mock.starts==starts && s->player.source==RADIO_FM);
    CHECK(labels_fit(s->view.screen));
    CHECK(capture(s,directory,"u04-dab"));
    s->view.dab_legacy_unverified=true; s->view.dirty=true; pump(s,40);
    click(s,500,240); pump(s,40);
    CHECK(s->mock.starts==starts && s->player.source==RADIO_FM);
    CHECK(labels_fit(s->view.screen));
    CHECK(capture(s,directory,"consolidation9-dab-unverified"));
    s->view.fm_real=true; s->view.dirty=true; pump(s,40);
    CHECK(labels_fit(s->view.screen));
    CHECK(capture(s,directory,"dab-services-unverified"));
    click(s,740,414);
    CHECK(s->view.dab_scan_confirm && !app_runtime_scan_rescan_pending(&s->application));
    CHECK(labels_fit(s->view.screen));
    CHECK(capture(s,directory,"dab-scan-confirm"));
    click(s,740,374);
    CHECK(!s->view.dab_scan_confirm && !app_runtime_scan_rescan_pending(&s->application));
    click(s,230,414);
    CHECK(app_runtime_scan_rescan_pending(&s->application) && s->application.scan_mode==1);
    click(s,230,414);
    CHECK(!app_runtime_scan_rescan_pending(&s->application));
    click(s,740,414); click(s,230,374);
    CHECK(app_runtime_scan_rescan_pending(&s->application) && s->application.scan_mode==2);
    click(s,230,414);
    CHECK(!app_runtime_scan_rescan_pending(&s->application));
    const radio_catalog_t *saved_catalog=s->view.catalog;
    radio_catalog_t dab_fixture=*saved_catalog;
    const radio_item_t dab_service={"Radio servizio verificato","Multiplex di prova",0};
    dab_fixture.sources[RADIO_DAB]=(radio_collection_t){&dab_service,1};
    s->view.catalog=&dab_fixture;
    s->application.dab_verified=true;
    s->view.dab_legacy_unverified=false;
    s->view.dirty=true; pump(s,40);
    CHECK(labels_fit(s->view.screen));
    CHECK(capture(s,directory,"dab-services-verified"));
    static const uint8_t dab_keys[][DAB_FINGERPRINT_SIZE]={{42}};
    s->view.dab_favorite_keys=dab_keys; s->view.dab_favorite_count=1;
    s->view.dab_legacy_unverified=true; s->view.dirty=true; pump(s,40);
    click(s,713,104);
    CHECK(s->view.personal.favorites[RADIO_DAB].count==1 && s->mock.starts==starts);
    click(s,550,104);
    CHECK(s->view.favorite_list && find_label(s->view.screen,"Radio servizio verificato  ·  Rileggi servizi DAB"));
    click(s,300,169);
    CHECK(s->mock.starts==starts);
    click(s,550,104);
    s->view.dab_favorite_count=0;
    s->view.catalog=saved_catalog;
    s->application.dab_verified=false;
    s->view.fm_real=false;

    s->view.dab_legacy_unverified=false; s->view.dirty=true; pump(s,40);
    click(s,960,498);
    CHECK(s->player.status==PLAYER_STOPPED);
    click(s,95,104);
    click(s,500,240);
    click(s,960,498);
    pump(s,300);
    CHECK(s->player.status==PLAYER_STOPPED);
    click(s,900,566);
    CHECK(s->view.page==PAGE_SETTINGS && s->mock.starts==starts+1);
    CHECK(labels_fit(s->view.screen));
    CHECK(capture(s,directory,"u04-settings"));
    for(unsigned i=0;i<6;++i) {
        click(s,440,106+(int)i*60);
        CHECK(s->view.page==PAGE_DETAIL && s->view.detail==i);
        CHECK(labels_fit(s->view.screen));
        if(i==2) {
            CHECK(capture(s,directory,"uscite-audio"));
            CHECK(find_label(s->view.screen,"Uscite audio"));
        }
        if(i==5) {
            s->view.fm_real=true;
            for(unsigned time_available=0;time_available<2;++time_available) {
                if(time_available) app_runtime_bind_time(&s->application,NULL,
                    diagnostic_time_submit,diagnostic_time_snapshot);
                (void)app_runtime_scan_observe(&s->application,false,false,false,true,false);
                s->view.dirty=true; pump(s,40);
                click(s,time_available?550:250,time_available?326:300);
                CHECK(app_runtime_scan_rescan_pending(&s->application));
                app_runtime_scan_rescan_ack(&s->application);
                (void)app_runtime_scan_observe(&s->application,true,false,false,true,false);
                s->view.dirty=true; pump(s,40);
                CHECK(labels_fit(s->view.screen));
                CHECK(capture(s,directory,time_available?"fm-scan-stop-time":"fm-scan-stop"));
                click(s,time_available?550:250,time_available?326:300);
                CHECK(!app_runtime_scan_rescan_pending(&s->application));
                CHECK(app_runtime_scan_plan(&s->application,
                    (app_scan_inputs_t){.scan_running=true}).cancel);
            }
            app_runtime_bind_time(&s->application,NULL,NULL,NULL);
            (void)app_runtime_scan_observe(&s->application,false,false,false,true,false);
            s->view.fm_real=false;
            s->view.dirty=true; pump(s,40);
        }
        click(s,46,30);
        CHECK(s->view.page==PAGE_SETTINGS);
    }
    s->view.page=PAGE_RADIO; s->view.radio_tab=RADIO_FM;
    s->view.dirty=true; pump(s,40);
    unsigned starts_before=s->mock.starts;
    click(s,713,104);
    CHECK(s->view.personal.favorites[RADIO_FM].count==1 && s->mock.starts==starts_before);
    click(s,713,104);
    CHECK(s->view.personal.favorites[RADIO_FM].count==1);
    click(s,550,104);
    CHECK(s->view.favorite_list && find_label(s->view.screen,"Modifica"));
    CHECK(capture(s,directory,"preferiti-fm"));
    click(s,300,169); pump(s,290);
    CHECK(s->player.status==PLAYER_PLAYING && s->player.source==RADIO_FM);
    click(s,960,498);
    CHECK(s->player.status==PLAYER_STOPPED);
    click(s,900,566);
    radio_view_input(&s->view,INPUT_NAVIGATE,11,SDL_GetTicks());
    pump(s,40);
    lv_obj_t *eq_link=find_label(s->view.screen,"Equalizzatore");
    CHECK(eq_link);
    lv_obj_send_event(lv_obj_get_parent(eq_link),LV_EVENT_CLICKED,NULL); pump(s,40);
    CHECK(s->view.page==PAGE_DETAIL && s->view.eq_sliders[2]);
    CHECK(labels_fit(s->view.screen));
    CHECK(capture(s,directory,"equalizzatore"));
    lv_obj_t *slider=s->view.eq_sliders[2];
    lv_slider_set_value(slider,9,LV_ANIM_OFF);
    lv_obj_send_event(slider,LV_EVENT_VALUE_CHANGED,NULL);
    CHECK(s->view.eq.curve[EQ_INTERNAL].db[2]==3);
    lv_area_t area;
    lv_obj_get_coords(slider,&area);
    CHECK(area.y2-area.y1>area.x2-area.x1);
    click(s,744,369);
    CHECK(s->view.form.root);
    lv_textarea_set_text(s->view.form.field,"Ascolto");
    lv_obj_send_event(lv_obj_get_child(s->view.form.root,-1),LV_EVENT_READY,NULL); pump(s,40);
    CHECK(s->view.personal.presets.count==1);
    click(s,110,388);
    CHECK(s->view.eq.curve[EQ_INTERNAL].db[2]==0);
    click(s,725,205);
    CHECK(s->view.eq.curve[EQ_INTERNAL].db[2]==3 && s->mock.starts==starts_before+1);
    click(s,46,30);
    s->view.settings_focus=0; s->view.dirty=true; pump(s,40);
    if(s->view.settings_list) lv_obj_scroll_to_y(s->view.settings_list,0,LV_ANIM_OFF);
    radio_view_input(&s->view,INPUT_NAVIGATE,6,SDL_GetTicks());
    pump(s,40);
    CHECK(s->view.settings_focus==6);
    click(s,350,400);
    CHECK(s->view.page==PAGE_DETAIL && find_label(s->view.screen,"Aggiornamenti"));
    s->view.app_version="connected-11";
    s->view.update=(update_status_t){.configured=true};
    s->view.dirty=true; pump(s,40);
    CHECK(find_label(s->view.screen,"connected-11") && find_label(s->view.screen,"Non disponibile"));
    CHECK(find_label(s->view.screen,"Offline"));
    update_action_t requested=UPDATE_INSTALL;
    s->application.ports.connected_context=&requested; s->application.ports.update_request=record_update;
    s->view.update.online=true; s->view.update.checked=true;
    strcpy(s->view.update.previous,"connected-10");
    s->view.dirty=true; pump(s,40);
    CHECK(find_label(s->view.screen,"connected-10"));
    CHECK(find_label(s->view.screen,"Nessun aggiornamento disponibile"));
    click(s,180,368); CHECK(requested==UPDATE_CHECK);
    s->view.update.checking=true; s->view.dirty=true; pump(s,40);
    CHECK(find_label(s->view.screen,"Verifica in corso"));
    s->view.update.checking=false;
    strcpy(s->view.update.available,"connected-12");
    s->view.dirty=true; pump(s,40);
    CHECK(find_label(s->view.screen,"connected-12") && !find_label(s->view.screen,"Installa"));
    click(s,495,368); CHECK(requested==UPDATE_DOWNLOAD);
    s->view.update.busy=true;
    strcpy(s->view.update.notice,"Download in corso");
    s->view.dirty=true; pump(s,40);
    CHECK(find_label(s->view.screen,"Download in corso"));
    requested=UPDATE_CHECK; click(s,495,368); CHECK(requested==UPDATE_CHECK);
    s->view.update.busy=false;
    strcpy(s->view.update.notice,"Download non riuscito");
    s->view.dirty=true; pump(s,40);
    CHECK(find_label(s->view.screen,"Download non riuscito"));
    s->view.update.staged=true; s->view.update.notice[0]=0;
    s->view.dirty=true; pump(s,40);
    CHECK(labels_fit(s->view.screen) && find_label(s->view.screen,"Installa"));
    click(s,495,368); CHECK(requested==UPDATE_INSTALL);
    s->application.ports.update_request=NULL; s->application.ports.connected_context=NULL;
    s->view.app_version=NULL; s->view.update=(update_status_t){0};
    s->view.settings_focus=0;
    click(s,46,30); CHECK(s->view.page==PAGE_SETTINGS);
    click(s,646,566);
    click(s,246,104); /* microSD */
    click(s,300,190);
    pump(s,300);
    CHECK(s->player.source==RADIO_SD && s->player.status==PLAYER_PLAYING);
    CHECK(labels_fit(s->view.screen));
    CHECK(capture(s,directory,"u04-sd"));
    click(s,960,498);
    s->mock.fail_next=true;
    click(s,300,190);
    pump(s,300);
    CHECK(s->player.status==PLAYER_ERROR);
    CHECK(capture(s,directory,"u04-error"));
    click(s,960,498);
    for(unsigned i=0;i<30;++i) {
        click(s,(i%4)*252+130,566);
        CHECK(s->player.status==PLAYER_STOPPED);
    }
    click(s,394,566);
    click(s,95,104);
    unsigned initial_focus=s->view.focus[RADIO_FM];
    unsigned initial_starts=s->mock.starts;
    key(s,SDLK_RIGHT,true); key(s,SDLK_RIGHT,false);
    CHECK(s->view.focus[RADIO_FM]==initial_focus+1 && s->mock.starts==initial_starts);
    key(s,SDLK_LEFT,true); key(s,SDLK_LEFT,false);
    CHECK(s->view.focus[RADIO_FM]==initial_focus);
    key(s,SDLK_UP,true); key(s,SDLK_UP,false);
    CHECK(s->controls.volume==26 && s->controls.volume_visible);
    key(s,SDLK_DOWN,true); key(s,SDLK_DOWN,false);
    CHECK(s->controls.volume==25);
    key(s,SDLK_m,true); key(s,SDLK_m,false);
    CHECK(s->controls.muted && labels_fit(s->view.screen));
    CHECK(capture(s,directory,"u06-volume"));
    key(s,SDLK_m,true); key(s,SDLK_m,false);
    CHECK(!s->controls.muted);
    click(s,500,240); pump(s,300);
    CHECK(s->player.status==PLAYER_PLAYING);
    key(s,SDLK_SPACE,true); key(s,SDLK_SPACE,false);
    CHECK(s->controls.power==CONTROL_STANDBY && s->player.status==PLAYER_STOPPED);
    CHECK(labels_fit(s->view.screen) && capture(s,directory,"u06-standby"));
    initial_starts=s->mock.starts;
    click(s,500,240); /* Wake over a station: it must not also activate it. */
    CHECK(s->controls.power==CONTROL_AWAKE && s->mock.starts==initial_starts);
    key(s,SDLK_SPACE,true); pump(s,INPUT_LONG_MS+30);
    CHECK(s->controls.power==CONTROL_SHUTDOWN_PREVIEW);
    key(s,SDLK_SPACE,false);
    CHECK(s->controls.power==CONTROL_SHUTDOWN_PREVIEW && s->mock.starts==initial_starts);
    CHECK(labels_fit(s->view.screen) && capture(s,directory,"u06-shutdown"));
    click(s,400,300);
    CHECK(s->controls.power==CONTROL_SHUTDOWN_PREVIEW); /* U24 cannot cancel shutdown by touch. */
    s->controls.power=CONTROL_AWAKE; ++s->controls.revision; s->view.dirty=true;
    radio_view_refresh(&s->view); /* Reset only the simulator fixture for later gates. */
    key(s,SDLK_SPACE,true);
    SDL_Event focus={0}; focus.type=SDL_WINDOWEVENT; focus.window.event=SDL_WINDOWEVENT_FOCUS_LOST;
    SDL_PushEvent(&focus); pump(s,30);
    key(s,SDLK_SPACE,false);
    CHECK(s->controls.power==CONTROL_AWAKE);
    pump(s,CONTROL_OVERLAY_MS+30);
    CHECK(!s->controls.volume_visible);
    s->mock.release_delay=350;
    click(s,500,240); pump(s,300);
    CHECK(s->player.status==PLAYER_PLAYING);
    initial_starts=s->mock.starts;
    click(s,500,240);
    CHECK(s->player.status==PLAYER_STOPPING && s->mock.starts==initial_starts);
    CHECK(labels_fit(s->view.screen) && capture(s,directory,"u07-stopping"));
    click(s,646,566);
    CHECK(s->view.page==PAGE_MUSIC && s->player.status==PLAYER_STOPPING);
    click(s,960,498);
    pump(s,500);
    CHECK(s->player.status==PLAYER_STOPPED && s->mock.starts==initial_starts);
    click(s,300,190); pump(s,300);
    CHECK(s->player.status==PLAYER_PLAYING);
    wifi_state_t wifi={0}; wifi_fixture_t wifi_fixture={0};
    wifi.count=4;
    for(unsigned i=0;i<wifi.count;++i) {
        char ssid[33]; snprintf(ssid,sizeof(ssid),"Rete di prova %02u",i);
        CHECK(wifi_decode_ssid(ssid,&wifi.networks[i]));
        wifi.networks[i].signal=-30-(int)i; wifi.networks[i].supported=i!=1;
    }
    snprintf(wifi.message,sizeof(wifi.message),"Seleziona una rete WPA2. 4 reti trovate.");
    radio_view_network_state(&s->view,NULL,&wifi,NULL); s->application.ports.wifi=(wifi_port_t){&wifi_fixture,wifi_request_fixture};
    pump(s,40);
    click(s,890,564); click(s,300,286);
    CHECK(s->view.wifi_list && labels_fit(s->view.screen));
    CHECK(capture(s,directory,"u13-wifi-networks"));
    unsigned before_drag=wifi_fixture.calls;
    drag(s,300,320,195);
    CHECK(!s->view.form.root && wifi_fixture.calls==before_drag);
    CHECK(lv_obj_get_scroll_y(s->view.wifi_list)>40);
    lv_obj_scroll_to_y(s->view.wifi_list,0,LV_ANIM_OFF);
    click(s,630,102); CHECK(wifi_fixture.action==WIFI_SCAN && wifi_fixture.calls==1);
    click(s,300,256); CHECK(!s->view.form.root); /* Unsupported network. */
    click(s,300,202); CHECK(s->view.form.root);
    lv_textarea_set_text(s->view.form.field,"U13-test-only");
    keyboard=lv_obj_get_child(s->view.form.root,-1);
    lv_obj_send_event(keyboard,LV_EVENT_READY,NULL); pump(s,40);
    CHECK(wifi_fixture.action==WIFI_CONNECT && !strcmp(wifi_fixture.password,"U13-test-only"));
    CHECK(!strcmp(wifi_fixture.network.ssid,"Rete di prova 00") && !s->view.form.root);
    lv_obj_scroll_to_y(s->view.wifi_list,50,LV_ANIM_OFF);
    s->view.dirty=true; pump(s,40);
    CHECK(lv_obj_get_scroll_y(s->view.wifi_list)==50);
    wifi.busy=true; radio_view_network_state(&s->view,NULL,&wifi,NULL); pump(s,40);
    unsigned requests=wifi_fixture.calls;
    click(s,630,102); CHECK(wifi_fixture.calls==requests);
    click(s,870,102); CHECK(s->view.wifi_forget_confirm);
    click(s,150,296); CHECK(wifi_fixture.action==WIFI_FORGET && !s->view.wifi_forget_confirm);
    wifi.busy=false; wifi.connected=true;
    snprintf(wifi.message,sizeof(wifi.message),"Connesso. IP e DNS verificati.");
    snprintf(wifi.address,sizeof(wifi.address),"192.0.2.123");
    snprintf(wifi.connected_ssid,sizeof(wifi.connected_ssid),"Rete di prova 00");
    radio_view_network_state(&s->view,NULL,&wifi,NULL); pump(s,40);
    CHECK(labels_fit(s->view.screen) && capture(s,directory,"u13-wifi-connected"));
    CHECK(s->player.status==PLAYER_PLAYING);
    wifi.connected=false; radio_view_network_state(&s->view,NULL,&wifi,NULL); pump(s,40);
    click(s,350,102); CHECK(s->view.wifi_edit && s->view.wifi_manual);
    CHECK(labels_fit(s->view.screen) && capture(s,directory,"r7-hidden-network"));
    click(s,250,156); CHECK(s->view.form.root);
    lv_textarea_set_text(s->view.form.field,"Rete nascosta");
    lv_obj_send_event(lv_obj_get_child(s->view.form.root,-1),LV_EVENT_READY,NULL); pump(s,40);
    CHECK(!strcmp(s->view.wifi_selected.ssid,"Rete nascosta") && s->view.wifi_selected.hidden);
    s->view.wifi_selected.security=WIFI_EAP; s->view.dirty=true; pump(s,40);
    CHECK(labels_fit(s->view.screen) && capture(s,directory,"r7-enterprise"));
    click(s,250,210); CHECK(s->view.wifi_selected.eap==WIFI_TTLS_PAP);
    click(s,750,210); CHECK(s->view.form.root);
    lv_textarea_set_text(s->view.form.field,"user@example.test");
    lv_obj_send_event(lv_obj_get_child(s->view.form.root,-1),LV_EVENT_READY,NULL); pump(s,40);
    CHECK(!strcmp(s->view.wifi_selected.identity,"user@example.test"));
    s->view.wifi_selected.security=WIFI_WEP; s->view.dirty=true; pump(s,40);
    CHECK(labels_fit(s->view.screen) && capture(s,directory,"r7-wep"));
    click(s,750,210); CHECK(s->view.wifi_selected.wep_index==1);
    click(s,870,102); CHECK(!s->view.wifi_edit);
    radio_view_network_state(&s->view,NULL,NULL,NULL); s->view.dirty=true; pump(s,40);
    bt_state_t bt={.available=true,.count=2}; bt_fixture_t bf={0};
    snprintf(bt.devices[0].path,128,"/org/bluez/hci0/dev_01_02_03_04_05_06");
    snprintf(bt.devices[0].name,96,"Beats Fit Pro"); snprintf(bt.devices[0].address,18,"01:02:03:04:05:06");
    snprintf(bt.devices[1].path,128,"/org/bluez/hci0/dev_01_02_03_04_05_07");
    snprintf(bt.devices[1].name,96,"01:02:03:04:05:07");
    snprintf(bt.message,160,"Stato aggiornato. Solo uscita A2DP; nessun avvio audio.");
    radio_view_network_state(&s->view,NULL,NULL,&bt);
    app_runtime_bind_bluetooth(&s->application,(bt_port_t){&bf,bt_request_fixture});
    s->view.page=PAGE_SETTINGS; s->view.dirty=true; pump(s,40);
    click(s,300,348); CHECK(s->view.detail==4 && s->view.bluetooth_list);
    unsigned bt_starts=s->mock.starts;
    CHECK(labels_fit(s->view.screen) && capture(s,directory,"u21-devices"));
    click(s,840,102); CHECK(bf.action==BT_SCAN && bf.calls==1);
    click(s,240,198); CHECK(!strcmp(s->view.bluetooth_selected,bt.devices[0].path));
    click(s,120,365); CHECK(bf.action==BT_PAIR && !strcmp(bf.path,bt.devices[0].path));
    bt.busy=true; bt.phase=BT_PAIRING; snprintf(bt.message,160,"Associazione in corso...");
    radio_view_network_state(&s->view,NULL,NULL,&bt); pump(s,40); unsigned bt_calls=bf.calls;
    click(s,375,365); CHECK(bf.calls==bt_calls);
    click(s,840,102); CHECK(bf.action==BT_CANCEL);
    click(s,100,566); CHECK(s->view.page==PAGE_HOME); /* Navigation remains responsive while backend waits. */
    s->view.page=PAGE_DETAIL; s->view.detail=4;
    bt.busy=false; bt.phase=BT_IDLE; snprintf(bt.message,160,"Stato aggiornato. Solo uscita A2DP; nessun avvio audio.");
    bt.devices[0].paired=true; bt.devices[0].resolved=true; bt.devices[0].sink=true;
    radio_view_network_state(&s->view,NULL,NULL,&bt); pump(s,40); click(s,375,365); CHECK(bf.action==BT_CONNECT);
    bt.devices[0].connected=true; bt.devices[0].pcm=true; radio_view_network_state(&s->view,NULL,NULL,&bt); pump(s,40);
    CHECK(labels_fit(s->view.screen) && capture(s,directory,"u21-connected"));
    click(s,620,365); CHECK(bf.action==BT_DISCONNECT);
    click(s,870,365); CHECK(s->view.bluetooth_forget_confirm);
    CHECK(labels_fit(s->view.screen) && capture(s,directory,"u21-forget-confirm"));
    click(s,440,307); CHECK(!s->view.bluetooth_forget_confirm && bf.action==BT_DISCONNECT);
    click(s,870,365); click(s,130,307); CHECK(bf.action==BT_FORGET && !strcmp(bf.path,bt.devices[0].path));
    bt.count=0; radio_view_network_state(&s->view,NULL,NULL,&bt); pump(s,40); CHECK(capture(s,directory,"u21-absent"));
    bt.available=false; snprintf(bt.message,160,"Servizio Bluetooth non disponibile.");
    radio_view_network_state(&s->view,NULL,NULL,&bt); pump(s,40); CHECK(labels_fit(s->view.screen) && capture(s,directory,"u21-unavailable"));
    CHECK(s->mock.starts==bt_starts && s->player.status==PLAYER_PLAYING);
    radio_view_network_state(&s->view,NULL,NULL,NULL);
    /* U14 uses the full embedded snapshot, bounded to 24 LVGL rows per page. */
    s->view.web=&s->web; s->application.ports.web=&s->web; s->application.ports.web_select=web_catalog_select;
    s->view.page=PAGE_RADIO; s->view.radio_tab=RADIO_WEB; s->view.dirty=true; pump(s,40);
    CHECK(s->web.count>1000 && s->web.roma_count==2 && s->view.web_list);
    CHECK(lv_obj_get_child_count(s->view.web_list)==WEB_PAGE_SIZE);
    unsigned web_starts=s->mock.starts;
    CHECK(capture(s,directory,"u14-italia"));
    pointer_event(s,SDL_MOUSEBUTTONDOWN,270,345); pump(s,35);
    for(int y=345;y>=210;y-=15) {
        SDL_Event move={0}; move.type=SDL_MOUSEMOTION; move.motion.windowID=s->window_id;
        move.motion.state=SDL_BUTTON_LMASK; move.motion.x=270; move.motion.y=y;
        SDL_PushEvent(&move); pump(s,20);
    }
    pointer_event(s,SDL_MOUSEBUTTONUP,270,210); pump(s,350);
    CHECK(lv_obj_get_scroll_y(s->view.web_list)>0 && !s->web.has_selection);
    int32_t web_scroll=lv_obj_get_scroll_y(s->view.web_list);
    s->view.dirty=true; pump(s,40);
    CHECK(lv_obj_get_scroll_y(s->view.web_list)==web_scroll);
    click(s,500,414); CHECK(s->view.web_page[0]==1);
    CHECK(lv_obj_get_scroll_y(s->view.web_list)==0);
    click(s,900,104); CHECK(s->view.web_roma && lv_obj_get_child_count(s->view.web_list)==2);
    click(s,270,195); CHECK(s->web.has_selection && s->web.stations[s->web.selected].roma);
    CHECK(s->mock.starts==web_starts && capture(s,directory,"u14-roma-selected"));
    click(s,720,104); CHECK(!s->view.web_roma && s->view.web_page[0]==1);
    click(s,270,195); CHECK(s->web.selected==WEB_PAGE_SIZE);
    CHECK(s->mock.starts==web_starts);
    click(s,100,566); click(s,390,566);
    CHECK(s->view.radio_tab==RADIO_WEB && s->view.web_page[0]==1);
    s->view.web_page[0]=(s->web.count-1)/WEB_PAGE_SIZE;
    s->view.dirty=true; pump(s,40);
    CHECK(lv_obj_get_child_count(s->view.web_list)==s->web.count%WEB_PAGE_SIZE);
    click(s,270,195); CHECK(s->web.selected==s->view.web_page[0]*WEB_PAGE_SIZE);
    CHECK(s->mock.starts==web_starts && capture(s,directory,"u14-last-page"));
    web_catalog_t absent={.status=WEB_ABSENT};
    s->view.web=&absent; s->application.ports.web=&absent; s->application.ports.web_select=web_catalog_select; s->view.dirty=true; pump(s,40);
    CHECK(!s->view.web_list && capture(s,directory,"u14-absent"));
    absent.status=WEB_INVALID; s->view.dirty=true; pump(s,40);
    CHECK(!s->view.web_list && capture(s,directory,"u14-invalid"));
    absent.status=WEB_EMPTY; s->view.dirty=true; pump(s,40);
    CHECK(!s->view.web_list && capture(s,directory,"u14-empty"));
    s->view.web=&s->web; s->application.ports.web=&s->web; s->application.ports.web_select=web_catalog_select; s->view.dirty=true; pump(s,40);
    /* U15 presentation uses the same page; only the audio adapter is mocked. */
    player_stop(&s->player,lv_tick_get()); pump(s,400);
    s->mock.release_delay=100;
    web_station_t station={.id="test",.name="Radio Rock Roma",.url="http://127.0.0.1/live",.codec="MP3"};
    web_catalog_t fixture={.stations=&station,.count=1,.status=WEB_READY};
    s->view.web=&fixture; s->application.ports.web=&fixture; s->application.ports.web_select=web_catalog_select; s->view.web_real=true; s->view.web_roma=false;
    s->view.web_page[0]=0; s->view.web_scroll[0]=0; s->view.dirty=true; pump(s,40);
    unsigned before=s->mock.starts;
    click(s,270,195); CHECK(fixture.has_selection && s->mock.starts==before);
    CHECK(labels_fit(s->view.screen) && capture(s,directory,"u15-selected"));
    click(s,700,338);
    CHECK(s->view.personal.favorites[RADIO_WEB].count==1 && s->mock.starts==before);
    click(s,905,157);
    CHECK(s->view.favorite_list);
    fixture.count=0; fixture.has_selection=false; s->view.dirty=true; pump(s,40);
    CHECK(find_label(s->view.screen,"Radio Rock Roma  ·  Non disponibile"));
    click(s,300,169);
    CHECK(s->mock.starts==before);
    fixture.count=1; fixture.has_selection=true; s->view.dirty=true; pump(s,40);
    CHECK(find_label(s->view.screen,"Radio Rock Roma"));
    click(s,550,104);
    click(s,710,414); CHECK(s->player.status==PLAYER_STARTING);
    s->player.progress=AUDIO_CONNECTED; ++s->player.revision; pump(s,10);
    CHECK(capture(s,directory,"u15-connected"));
    s->player.progress=AUDIO_BUFFERING; ++s->player.revision; pump(s,10);
    CHECK(capture(s,directory,"u15-buffering"));
    click(s,890,414); pump(s,150); CHECK(s->player.status==PLAYER_STOPPED);
    click(s,710,414); pump(s,350); CHECK(s->player.status==PLAYER_PLAYING);
    CHECK(labels_fit(s->view.screen) && capture(s,directory,"u15-playing"));
    click(s,890,414); pump(s,150); CHECK(s->player.status==PLAYER_STOPPED);
    s->player.source=RADIO_WEB; s->player.status=PLAYER_ERROR; ++s->player.revision; pump(s,40);
    CHECK(capture(s,directory,"u15-error"));
    station.codec="AAC"; s->view.dirty=true; pump(s,40);
    before=s->mock.starts; click(s,710,414); CHECK(s->mock.starts==before+1);
    CHECK(labels_fit(s->view.screen) && capture(s,directory,"u15-aac-available"));
    s->view.web=&s->web; s->application.ports.web=&s->web; s->application.ports.web_select=web_catalog_select; s->view.web_real=false;
    player_stop(&s->player,lv_tick_get()); pump(s,180);
    s->view.directory_open=true;
    s->application.ports.directory_request=directory_fixture_request;
    s->application.ports.directory_play=directory_fixture_play;
    s->application.ports.directory_audio=&s->view.directory_page.stations[0];
    s->application.ports.connected_context=&s->view;
    s->view.directory_page=(web_directory_page_t){
        .status=WEB_DIRECTORY_READY,.total=1,.count=1,
        .stations={{.id="fixture",.name="Radio Jazz",.country="IT",.url="https://example.net/live"}},
        .facet_count={1},.facets={{{.value="IT",.count=1}}},
    };
    s->view.dirty=true; pump(s,40);
    CHECK(labels_fit(s->view.screen) && capture(s,directory,"web-directory"));
    click(s,218,180); CHECK(s->view.directory_filters);
    click(s,150,219); CHECK(s->view.directory_values);
    click(s,180,242); CHECK(!s->view.directory_values);
    CHECK(!strcmp(s->view.directory_query.filter[WEB_FILTER_COUNTRY],"IT"));
    click(s,218,180); CHECK(!s->view.directory_filters);
    before=s->mock.starts;
    click(s,710,414); CHECK(s->mock.starts==before+1 && s->player.item==WEB_DIRECTORY_ITEM);
    pump(s,350); CHECK(s->player.status==PLAYER_PLAYING);
    click(s,218,180); CHECK(s->view.directory_filters && s->player.status==PLAYER_PLAYING);
    click(s,890,414); pump(s,170); CHECK(s->player.status==PLAYER_STOPPED);
    click(s,218,180); CHECK(!s->view.directory_filters);
    click(s,710,414); pump(s,350); CHECK(s->player.status==PLAYER_PLAYING);
    s->application.ports.connected_context=NULL;
    /* Leave playback active: main must await asynchronous release on close. */
    SDL_Event close={0}; close.type=SDL_QUIT;
    SDL_PushEvent(&close);
    CHECK(atomic_load(&quit_requested));
    printf("PASS: %u SDL/LVGL checks, RGB565, navigation, async mock, stop, DAB, errors, close\n",checks);
#undef CHECK
    return 0;
}

static int fault_test(simulator_t *s, const char *directory)
{
    click(s,110,348);
    click(s,500,240); pump(s,300);
    if(s->player.status!=PLAYER_PLAYING) return 2;
    s->mock.release_delay=100; s->mock.fail_release=true;
    click(s,500,240); pump(s,200);
    if(s->player.status!=PLAYER_FAULT || !s->player.owned) return 2;
    unsigned starts=s->mock.starts;
    if(!labels_fit(s->view.screen) || !capture(s,directory,"u07-release-fault")) return 2;
    click(s,646,566); click(s,300,190);
    if(s->view.page!=PAGE_MUSIC || s->mock.starts!=starts) return 2;
    click(s,960,498);
    if(s->player.status!=PLAYER_FAULT) return 2;
    puts("FAULT_TEST_PASS: navigation responsive, restart blocked, fault retained");
    return 0;
}
typedef struct { cd_snapshot_t snapshot; cd_command_t last; unsigned commands; } cd_fixture_t;
static bool cd_fixture_command(void *context,cd_command_t command)
{
    cd_fixture_t *f=context; f->last=command; ++f->commands;
    if(command==CD_CMD_EJECT) { f->snapshot.state=CD_ABSENT; f->snapshot.count=0; }
    else if(command==CD_CMD_PAUSE) f->snapshot.state=CD_PAUSED;
    else if(command==CD_CMD_RESUME) f->snapshot.state=CD_PLAYING;
    else if(command==CD_CMD_REPEAT) f->snapshot.repeat=!f->snapshot.repeat;
    else if(command==CD_CMD_SHUFFLE) f->snapshot.shuffle=!f->snapshot.shuffle;
    ++f->snapshot.revision; return true;
}
static cd_snapshot_t cd_fixture_snapshot(void *context)
{ return ((cd_fixture_t *)context)->snapshot; }
static int cd_test(simulator_t *s,const char *directory)
{
    /* The device keeps the Web catalog attached while displaying CD controls. */
    s->view.web=&s->web; s->application.ports.web=&s->web; s->application.ports.web_select=web_catalog_select;
    bool web_selected=s->web.has_selection;
    unsigned web_index=s->web.selected;
    cd_fixture_t fixture={.snapshot={.state=CD_READY,.first=1,.last=10,.count=10,.safe=true,.revision=1}};
    for(unsigned i=0;i<10;++i) { fixture.snapshot.tracks[i]=i+1; fixture.snapshot.durations[i]=155+i*10; }
    strcpy(fixture.snapshot.titles[0],"Prima luce");
    app_runtime_bind_cd(&s->application,(app_cd_port_t){&fixture,cd_fixture_command,cd_fixture_snapshot,NULL},false);
    s->view.dirty=true; pump(s,100);
    if(s->mock.starts || !labels_fit(s->view.screen)) return 2;
    click(s,650,348); /* Home -> CD: browsing must stay silent. */
    if(s->view.page!=PAGE_MUSIC || s->view.music_tab!=RADIO_CD || s->mock.starts) return 2;
    if(!labels_fit(s->view.screen) || !capture(s,directory,"u16-cd-toc")) return 2;
    if(!s->view.cd_list || lv_obj_get_child_count(s->view.cd_list)!=10) return 2;
    lv_obj_scroll_to_y(s->view.cd_list,270,LV_ANIM_OFF); pump(s,50);
    if(lv_obj_get_scroll_y(s->view.cd_list)<200) return 2;
    s->view.dirty=true; pump(s,80);
    if(lv_obj_get_scroll_y(s->view.cd_list)<200) return 2;
    lv_obj_scroll_to_y(s->view.cd_list,0,LV_ANIM_OFF); pump(s,50);
    click(s,80,198); pump(s,250);
    if(s->player.source!=RADIO_CD || s->player.item!=0 || s->player.status!=PLAYER_PLAYING) return 2;
    fixture.snapshot.state=CD_PLAYING; ++fixture.snapshot.revision; pump(s,40);
    unsigned pause_before=fixture.commands;
    click(s,620,235); if(fixture.commands!=pause_before+1 || fixture.last!=CD_CMD_PAUSE) return 2;
    click(s,620,235); if(fixture.last!=CD_CMD_RESUME) return 2;
    unsigned before=fixture.commands;
    pointer_event(s,SDL_MOUSEBUTTONDOWN,620,235); pump(s,35);
    SDL_Event drift={0}; drift.type=SDL_MOUSEMOTION; drift.motion.windowID=s->window_id;
    drift.motion.state=SDL_BUTTON_LMASK; drift.motion.x=641; drift.motion.y=229;
    SDL_PushEvent(&drift); pump(s,35);
    pointer_event(s,SDL_MOUSEBUTTONUP,641,229); pump(s,35);
    if(fixture.commands!=before+1 || fixture.last!=CD_CMD_PAUSE) return 2;
    click(s,620,235); if(fixture.last!=CD_CMD_RESUME) return 2;
    click(s,620,295); if(fixture.last!=CD_CMD_PREVIOUS) return 2;
    click(s,720,295); if(fixture.last!=CD_CMD_SEEK_BACK) return 2;
    click(s,820,295); if(fixture.last!=CD_CMD_SEEK_FORWARD) return 2;
    click(s,920,295); if(fixture.last!=CD_CMD_NEXT) return 2;
    click(s,620,355); if(fixture.last!=CD_CMD_REPEAT || !fixture.snapshot.repeat) return 2;
    click(s,820,355); if(fixture.last!=CD_CMD_SHUFFLE || !fixture.snapshot.shuffle) return 2;
    if(!labels_fit(s->view.screen) || !capture(s,directory,"u17-cd-controls")) return 2;
    click(s,882,235); if(fixture.last!=CD_CMD_EJECT || fixture.snapshot.state!=CD_ABSENT) return 2;
    pump(s,200); if(!labels_fit(s->view.screen) || !capture(s,directory,"u16-cd-absent")) return 2;
    if(s->web.has_selection!=web_selected || s->web.selected!=web_index) return 2;
    unsigned starts=s->mock.starts;
    fixture.snapshot.state=CD_READY; fixture.snapshot.count=2; ++fixture.snapshot.revision;
    pump(s,400);
    if(s->mock.starts!=starts+1 || s->player.source!=RADIO_CD || s->player.item!=0) { fprintf(stderr,"CD insertion starts=%u baseline=%u item=%u\n",s->mock.starts,starts,s->player.item); return 2; }
    app_runtime_stop(s->view.application,lv_tick_get()); pump(s,300);
    ++fixture.snapshot.revision; pump(s,200);
    if(s->mock.starts!=starts+1) return 2;
    fixture.snapshot.state=CD_ABSENT; fixture.snapshot.count=0; ++fixture.snapshot.revision; pump(s,100);
    fixture.snapshot.state=CD_DVD_RUNTIME_ERROR; ++fixture.snapshot.revision; pump(s,100);
    if(!find_label(s->view.screen,"Player DVD non disponibile") ||
       !find_label(s->view.screen,"Espelli") || s->mock.starts!=starts+1) return 2;
    click(s,120,235);
    if(fixture.last!=CD_CMD_REFRESH) return 2;
    fixture.snapshot.state=CD_DVD_READY; fixture.snapshot.dvd_title=3; ++fixture.snapshot.revision; pump(s,400);
    if(s->mock.starts!=starts+2 || s->player.item!=cd_dvd_request(0,3)) { fprintf(stderr,"DVD insertion starts=%u baseline=%u item=%u\n",s->mock.starts,starts,s->player.item); return 2; }
    puts("CD_UI_TEST_PASS browsing, CD-TEXT, transport, autoplay once per CD/DVD insertion");
    return 0;
}
typedef struct { sd_play_snapshot_t snapshot; cd_command_t last; unsigned commands; } sd_fixture_t;
static bool sd_fixture_command(void *context,cd_command_t command)
{
    sd_fixture_t *s=context; s->last=command; ++s->commands;
    if(command==CD_CMD_PAUSE) s->snapshot.paused=true;
    if(command==CD_CMD_RESUME) s->snapshot.paused=false;
    ++s->snapshot.revision; return true;
}
static sd_play_snapshot_t sd_fixture_snapshot(void *context) { return ((sd_fixture_t *)context)->snapshot; }
static void sd_fixture_scan(void *context) { (void)context; }
static void sd_fixture_cancel(void *context) { (void)context; }
static int sd_test(simulator_t *s,const char *directory)
{
    static sd_catalog_t catalog; static sd_fixture_t fixture; static cd_fixture_t cd;
    pthread_mutex_init(&catalog.lock,NULL);
    catalog.snapshot=(sd_snapshot_t){.state=SD_READY,.count=SD_MAX_FILES,.revision=1};
    for(unsigned i=0;i<SD_MAX_FILES;++i) snprintf(catalog.items[i].path,SD_PATH_SIZE,"Cartella %04u/uguale.wav",i);
    strcpy(catalog.items[1500].path,"Cinema/Un titolo molto lungo con accenti e parole ripetute fino al margine della riga - caff�.mp4");
    catalog.items[1500].kind=SD_VIDEO_FILE;
    fixture.snapshot=(sd_play_snapshot_t){.safe=true,.revision=1,.duration=30};
    app_runtime_bind_sd(&s->application,(app_sd_port_t){&fixture,sd_fixture_command,sd_fixture_snapshot,
        sd_fixture_scan,sd_fixture_cancel,NULL,&catalog,sd_catalog_port_snapshot,sd_catalog_port_page});
    cd.snapshot=(cd_snapshot_t){.state=CD_READY,.count=2,.revision=1};
    app_runtime_bind_cd(&s->application,(app_cd_port_t){&cd,cd_fixture_command,cd_fixture_snapshot,NULL},false);
    s->view.web=&s->web; s->application.ports.web=&s->web; s->application.ports.web_select=web_catalog_select; bool selected=s->web.has_selection; unsigned web_index=s->web.selected;
    player_request(&s->player,RADIO_FM,0,lv_tick_get()); pump(s,300);
    unsigned starts=s->mock.starts;
    click(s,870,348); pump(s,300);
    if(s->view.music_tab!=RADIO_SD || s->mock.starts!=starts || s->player.source!=RADIO_FM) return 2;
    if(!s->view.sd_list || lv_obj_get_child_count(s->view.sd_list)!=8) return 2;
    lv_obj_scroll_to_y(s->view.sd_list,64*1500,LV_ANIM_OFF); pump(s,100);
    if((unsigned)(uintptr_t)lv_obj_get_user_data(lv_obj_get_child(s->view.sd_list,1))<1499) return 2;
    pthread_mutex_lock(&catalog.lock);
    lv_obj_scroll_to_y(s->view.sd_list,64*1501,LV_ANIM_OFF);
    pthread_mutex_unlock(&catalog.lock);
    pump(s,100);
    if(s->view.sd_page_pending || lv_obj_has_flag(lv_obj_get_child(s->view.sd_list,1),LV_OBJ_FLAG_HIDDEN)) return 2;
    lv_obj_scroll_to_y(s->view.sd_list,64*1500,LV_ANIM_OFF);
    if(!capture(s,directory,"sd-long-video-row")) return 2;
    lv_obj_scroll_to_y(s->view.sd_list,0,LV_ANIM_OFF); pump(s,100);
    if(!capture(s,directory,"u18-sd-list")) return 2;
    click(s,90,200); pump(s,500);
    if(s->player.source!=RADIO_SD || s->player.item!=0 || s->player.status!=PLAYER_PLAYING) return 2;
    click(s,620,235); pump(s,300); if(fixture.last!=CD_CMD_PAUSE) return 2;
    click(s,620,235); pump(s,300); if(fixture.last!=CD_CMD_RESUME) return 2;
    click(s,620,295); if(fixture.last!=CD_CMD_PREVIOUS) return 2;
    click(s,720,295); if(fixture.last!=CD_CMD_SEEK_BACK) return 2;
    click(s,820,295); if(fixture.last!=CD_CMD_SEEK_FORWARD) return 2;
    click(s,920,295); if(fixture.last!=CD_CMD_NEXT) return 2;
    click(s,620,355); if(fixture.last!=CD_CMD_REPEAT) return 2;
    click(s,820,355); if(fixture.last!=CD_CMD_SHUFFLE) return 2;
    if(s->web.has_selection!=selected || s->web.selected!=web_index || cd.commands) return 2;
    if(!capture(s,directory,"u19-sd-controls")) return 2;
    s->view.music_tab=RADIO_CD; s->view.dirty=true; pump(s,200);
    if(s->player.source!=RADIO_SD || s->player.status!=PLAYER_PLAYING) return 2;
    s->view.music_tab=RADIO_SD; fixture.snapshot.video=true; fixture.snapshot.playing=true; ++fixture.snapshot.revision;
    s->view.dirty=true; pump(s,400);
    click(s,500,300); pump(s,100); if(fixture.last!=CD_CMD_VIDEO_SHOW) return 2;
    click(s,512,438); pump(s,100); if(fixture.last!=CD_CMD_VIDEO_PERCENT_FIRST+50) return 2;
    click(s,130,540); pump(s,100); if(fixture.last!=CD_CMD_SEEK_BACK) return 2;
    click(s,900,540); pump(s,400); if(s->player.owned) return 2;
    fixture.snapshot.video=false; fixture.snapshot.playing=false; fixture.snapshot.failed=true;
    fixture.snapshot.video_error=SD_VIDEO_ERROR_RUNTIME; ++fixture.snapshot.revision;
    s->mock.fail_next=true;
    click(s,90,200); pump(s,400);
    if(s->player.status!=PLAYER_ERROR || !find_label(s->view.screen,"Player video non disponibile") ||
       !s->view.sd_list || !labels_fit(s->view.screen)) return 2;
    puts("SD_UI_PASS full Web/CD/FM configuration, 2048 virtual rows, browse preserves audio, dispatch, controls");
    return 0;
}
static int bluetooth_test(simulator_t *s,const char *directory)
{
#define BT_CHECK(condition) do { if(!(condition)) { fprintf(stderr,"BT_UI_CHECK line=%d phase=%u busy=%u count=%u page=%u detail=%u\n",__LINE__,s->bluetooth.state.phase,s->bluetooth.state.busy,s->bluetooth.state.count,s->view.page,s->view.detail); return 2; } } while(0)
    pump(s,200); click(s,885,566); click(s,300,348);
    BT_CHECK(s->view.bluetooth_list);
    click(s,840,102); pump(s,800);
    BT_CHECK(s->bluetooth.state.busy && s->bluetooth.state.count==1);
    click(s,100,566); BT_CHECK(s->view.page==PAGE_HOME);
    click(s,885,566); click(s,300,348); click(s,840,102); pump(s,900);
    BT_CHECK(!s->bluetooth.state.busy && s->bluetooth.state.phase==BT_CANCELLED);
    click(s,240,198); click(s,120,365); pump(s,1000);
    BT_CHECK(s->bluetooth.state.devices[0].paired);
    click(s,375,365); pump(s,1000); BT_CHECK(s->bluetooth.state.devices[0].pcm);
    BT_CHECK(capture(s,directory,"u21-worker-connected"));
    click(s,620,365); pump(s,1000); BT_CHECK(!s->bluetooth.state.devices[0].connected);
    click(s,870,365); click(s,130,307); pump(s,1000);
    BT_CHECK(!s->bluetooth.state.count && !s->mock.starts);
    puts("BT_UI_WORKER_PASS: discovery/cancel, navigation, pairing, connection, disconnect, forget, no audio");
    return 0;
#undef BT_CHECK
}
typedef struct { unsigned operation,id; } camera_ui_fixture_t;

static bool camera_fixture_command(void *context,unsigned operation,unsigned id)
{
    camera_ui_fixture_t *fixture=context;
    *fixture=(camera_ui_fixture_t){operation,id};
    return true;
}

static void camera_swipe(simulator_t *s,int from,int to)
{
    int y=265,step=from<to?22:-22;
    pointer_event(s,SDL_MOUSEBUTTONDOWN,from,y);
    pump(s,35);
    for(int x=from;step>0?x<to:x>to;x+=step) {
        SDL_Event motion={0};
        motion.type=SDL_MOUSEMOTION;
        motion.motion.windowID=s->window_id;
        motion.motion.state=SDL_BUTTON_LMASK;
        motion.motion.x=x; motion.motion.y=y;
        SDL_PushEvent(&motion);
        pump(s,12);
    }
    pointer_event(s,SDL_MOUSEBUTTONUP,to,y);
    pump(s,65);
}

static int camera_test(simulator_t *s,const char *directory)
{
    camera_client_t *camera=calloc(1,sizeof(*camera));
    if(!camera) return 2;
    pthread_mutex_init(&camera->mutex,NULL);
    camera->status=(cam_snapshot_t){.state=CAM_READY,.safe=1,.count=6,.selected=1};
    snprintf(camera->status.message,sizeof(camera->status.message),"Foto salvata e verificata");
    for(unsigned i=0;i<6;i++) {
        camera->status.records[i].id=i+1;
        camera->status.records[i].pattern=i%2;
        for(unsigned y=0;y<CAM_THUMB_H;y++) for(unsigned x=0;x<CAM_THUMB_W;x++)
            camera->pixels.thumbs[i][y*CAM_THUMB_W+x]=(uint16_t)(((x/23+i)%7)*0x2492);
    }
    const char *raw=getenv("RADIO_CAMERA_FIXTURE");
    if(raw) {
        uint8_t *data=malloc(CAM_BYTES); FILE *f=fopen(raw,"rb");
        bool good=data && f && fread(data,1,CAM_BYTES,f)==CAM_BYTES && cam_convert(data,CAM_BYTES,camera->pixels.full,CAM_WIDTH,CAM_HEIGHT);
        if(f) fclose(f);
        free(data);
        if(!good) return 2;
        cam_thumbnail(camera->pixels.full,camera->pixels.thumbs[0]);
    }
    if(!radio_view_camera_state(&s->view,&camera->status,&camera->pixels,0)) return 2;
    const ui_page_t pages[]={PAGE_CAMERA,PAGE_GALLERY,PAGE_PHOTO,PAGE_CAMERA_DETAILS};
    const char *names[]={"camera","gallery","photo-1to1","details"};
    for(unsigned i=0;i<4;i++) {
        s->view.page=pages[i]; s->view.camera_zoom=true; s->view.dirty=true;
        pump(s,80); if(!capture(s,directory,names[i])) return 2;
    }
    camera_ui_fixture_t fixture={0};
    app_runtime_bind_camera(s->view.application,&fixture,camera_fixture_command);
    camera->pixels.advanced_gallery=true;
    camera->pixels.orientation[0]=1;
    s->view.page=PAGE_PHOTO;
    if(!radio_view_camera_state(&s->view,&camera->status,&camera->pixels,0)) return 2;
    pump(s,80);
    camera_swipe(s,180,520);
    if(fixture.operation) { fprintf(stderr,"Unexpected camera edge action %u/%u\n",fixture.operation,fixture.id); return 2; }
    camera_swipe(s,520,180);
    if(fixture.operation!=CAM_LOAD || fixture.id!=2 || s->view.camera_zoom) {
        fprintf(stderr,"Camera next action %u/%u zoom=%u\n",fixture.operation,fixture.id,s->view.camera_zoom);
        return 2;
    }
    camera->status.selected=2;
    if(!radio_view_camera_state(&s->view,&camera->status,&camera->pixels,0)) return 2;
    pump(s,80);
    camera_swipe(s,180,520);
    if(fixture.operation!=CAM_LOAD || fixture.id!=1) {
        fprintf(stderr,"Camera previous action %u/%u\n",fixture.operation,fixture.id);
        return 2;
    }
    click(s,900,291);
    if(fixture.operation!=CAM_ROTATE || fixture.id!=2) {
        fprintf(stderr,"Camera rotate action %u/%u\n",fixture.operation,fixture.id);
        return 2;
    }
    camera->pixels.orientation[1]=1;
    if(!radio_view_camera_state(&s->view,&camera->status,&camera->pixels,0)) return 2;
    pump(s,80);
    if(!capture(s,directory,"photo-rotated")) return 2;
    app_runtime_bind_camera(s->view.application,NULL,NULL);
    (void)radio_view_camera_state(&s->view,NULL,NULL,0);
    pthread_mutex_destroy(&camera->mutex); free(camera);
    puts("CAMERA_UI_PASS: swipe, boundary, rotate intent, zoom reset");
    return 0;
}
static int microphone_test(simulator_t *s,const char *directory)
{
    s->view.page=PAGE_SETTINGS; s->view.settings_focus=8; s->view.dirty=true; pump(s,80);
    if(!capture(s,directory,"microphone-settings")) return 2;
    click(s,350,400);
    if(s->view.page!=PAGE_MICROPHONE) return 2;
    if(!capture(s,directory,"microphone-empty")) return 2;
    click(s,200,144); if(s->view.microphone_source!=1) return 2;
    click(s,200,144); if(s->view.microphone_source!=2) return 2;
    s->view.microphone_status=(mic_snapshot_t){.safe=true,.count=2,.state=MIC_IDLE};
    for(unsigned i=0;i<2;i++) {
        s->view.microphone_status.records[i]=(mic_record_t){.id=i+1,.source=i,.frames=480000};
        snprintf(s->view.microphone_status.records[i].hash,65,"0123456789abcdef0123456789abcdef0123456789abcdef0123456789abcdef");
    }
    snprintf(s->view.microphone_status.message,192,"SIMULAZIONE UI - nessun audio acquisito");
    s->view.dirty=true; pump(s,80); if(!capture(s,directory,"microphone-archive")) return 2;
    click(s,300,350); if(s->view.microphone_selected!=1) return 2;
    s->view.microphone_status.busy=true; s->view.microphone_status.state=MIC_RECORDING;
    s->view.microphone_status.elapsed=4; s->view.microphone_status.levels[0].peak=12000;
    s->view.dirty=true; pump(s,80); if(!capture(s,directory,"microphone-recording")) return 2;
    click(s,200,144); if(s->view.microphone_source!=2) return 2; /* Busy source locked. */
    s->view.microphone_status.busy=false; s->view.microphone_status.safe=false;
    snprintf(s->view.microphone_status.message,192,"Cleanup non confermato: audio bloccato");
    s->view.dirty=true; pump(s,80); if(!capture(s,directory,"microphone-blocked")) return 2;
    s->view.microphone_status.safe=true;
    printf("MIC_UI_PASS simulated_states_only=1 navigation=1 source_lock=1 archive_selection=1\n");
    return 0;
}
static int browser_test(simulator_t *s,const char *directory)
{
    if(!getenv("RADIO_BROWSER_EXECUTABLE")) return 2;
    s->view.browser_audio_enabled=getenv("RADIO_BROWSER_TEST_AUDIO_LEASE")!=NULL;
    for(unsigned cycle=0;cycle<2;cycle++) {
        s->view.browser_resources_safe=false;
        s->view.page=PAGE_SETTINGS; s->view.settings_focus=10; s->view.dirty=true; pump(s,100);
        click(s,350,400);
        if(s->view.page!=PAGE_BROWSER) return 2;
        if(!lv_image_cache_is_enabled()) return 2;
        pump(s,150);
        if(s->view.browser.observed.active) return 2;
        if(lv_obj_has_flag(s->view.browser.startup_youtube,LV_OBJ_FLAG_HIDDEN)) return 2;
        const char *fixture=getenv("RADIO_BROWSER_TEST_URL");
        if(fixture) {
            click(s,200,80);
            lv_textarea_set_text(s->view.browser.address,fixture);
            click(s,960,88);
            if(strcmp(s->application.browser_flow.pending_address,fixture)) return 2;
        }
        s->view.browser_resources_safe=true;
        uint32_t started=SDL_GetTicks();
        while(!s->view.browser.observed.frame && SDL_GetTicks()-started<20000) pump(s,25);
        if(!s->view.browser.observed.frame || s->view.browser.observed.failed) return 2;
        if(s->view.browser_audio_enabled && (!s->player.owned || s->player.source!=RADIO_BROWSER)) return 2;
        if(fixture) {
            started=SDL_GetTicks();
            while(strcmp(s->view.browser.observed.url,fixture) && SDL_GetTicks()-started<8000) pump(s,25);
            if(strcmp(s->view.browser.observed.url,fixture)) return 2;
        } else if(strcmp(lv_textarea_get_text(s->view.browser.address),"")) return 2;
        if(!capture(s,directory,cycle?"browser-reopen":"browser-open")) return 2;
        if(getenv("RADIO_BROWSER_TEST_SCROLLBAR")) {
            drag(s,1000,140,430); pump(s,400);
            if(s->view.browser.scrollbar_dragging || !s->view.browser.scrollbar_gesture) return 2;
            if(!capture(s,directory,cycle?"browser-scroll-reopen":"browser-scroll")) return 2;
        }
        if(fixture) click(s,220,cycle?386:315);
        click(s,410,32);
        started=SDL_GetTicks();
        while(s->view.browser.observed.frame_height!=216 && SDL_GetTicks()-started<8000) pump(s,25);
        if(s->view.browser.observed.frame_height!=216) return 2;
        /* Allow compositor and display consumption after input, including
         * slower hosts. The producer now targets 200 ms with backpressure. */
        click(s,140,373); pump(s,2500);
        if(!capture(s,directory,cycle?"browser-password":"browser-keyboard")) return 2;
        if(cycle) {
            kill(s->view.browser.observed.process_id,SIGKILL);
            started=SDL_GetTicks();
            while(s->view.browser.observed.active && SDL_GetTicks()-started<8000) pump(s,25);
            if(s->view.browser.observed.active) return 2;
            if(s->view.browser_audio_enabled) {
                while(s->view.page!=PAGE_SETTINGS && SDL_GetTicks()-started<8000) pump(s,25);
                if(s->view.page!=PAGE_SETTINGS || s->player.owned) return 2;
            } else if(!s->view.browser.observed.failed) return 2;
        }
        if(s->view.page==PAGE_BROWSER) click(s,48,32);
        started=SDL_GetTicks();
        while(s->view.page!=PAGE_SETTINGS && SDL_GetTicks()-started<8000) pump(s,25);
        if(s->view.page!=PAGE_SETTINGS || s->view.browser.observed.active || s->player.owned) return 2;
        if(lv_image_cache_is_enabled()) return 2;
    }
    puts("BROWSER_UI_PASS host_only=1 open=2 keyboard=1 back=2 worker_crash=1 audio_stopped=1 resource_gate=1");
    return 0;
}
typedef struct {
    unsigned searches,cancels;
    youtube_search_result_t result;
} youtube_fixture_t;

static bool youtube_fixture_submit(void *context,const char *query)
{
    youtube_fixture_t *fixture=context;
    if(strcmp(query,"musica")) return false;
    ++fixture->searches;
    fixture->result=(youtube_search_result_t){.state=YOUTUBE_SEARCHING};
    return true;
}

static void youtube_fixture_cancel(void *context)
{
    youtube_fixture_t *fixture=context;
    ++fixture->cancels;
    fixture->result=(youtube_search_result_t){0};
}

static youtube_search_result_t youtube_fixture_snapshot(void *context)
{ return ((youtube_fixture_t *)context)->result; }

#define YOUTUBE_CHECK(condition) do { if(!(condition)) { fprintf(stderr,"YouTube check line %d: %s\n",__LINE__,#condition); return 1; } } while(0)

static int youtube_test(simulator_t *s)
{
    static youtube_fixture_t fixture;
    browser_view_t *view=&s->view.browser;
    app_runtime_bind_youtube(&s->application,(youtube_search_port_t){&fixture,youtube_fixture_submit,
        youtube_fixture_cancel,youtube_fixture_snapshot});
    view->youtube_online=true;
    s->view.browser_audio_enabled=true;
    s->view.browser_resources_safe=false;
    YOUTUBE_CHECK(player_request(&s->player,RADIO_FM,0,lv_tick_get()));
    s->view.page=PAGE_SETTINGS; s->view.settings_focus=10; s->view.dirty=true;
    pump(s,100);
    pump(s,260);
    click(s,350,400);
    YOUTUBE_CHECK(s->player.owned && s->player.source==RADIO_FM && s->player.status==PLAYER_PLAYING);
    YOUTUBE_CHECK(view->youtube_mode && view->root && !view->observed.active);
    YOUTUBE_CHECK(!lv_obj_has_flag(view->keyboard,LV_OBJ_FLAG_HIDDEN));
    lv_textarea_set_text(view->address,"musica");
    click(s,910,180);
    YOUTUBE_CHECK(fixture.searches==1 && view->youtube_waiting && !view->observed.active);
    const char *profile=getenv("RADIO_YOUTUBE_TEST_CONFIG");
    if(profile) {
        connected_config_t cfg;
        YOUTUBE_CHECK(connected_config_read(profile,&cfg));
        fixture.result=connected_youtube_search(&cfg,"musica",NULL);
        YOUTUBE_CHECK(fixture.result.state==YOUTUBE_FOUND);
    } else fixture.result=(youtube_search_result_t){.state=YOUTUBE_FOUND,.video_id="dQw4w9WgXcQ"};
    pump(s,100);
    YOUTUBE_CHECK(view->youtube_resolved && !view->youtube_visible);
    s->view.browser_resources_safe=true;
    uint32_t started=SDL_GetTicks();
    while(!view->youtube_submit_frame && SDL_GetTicks()-started<12000) pump(s,25);
    YOUTUBE_CHECK(view->youtube_submit_frame && view->youtube_visible && s->player.owned);
    pid_t pid=view->observed.process_id;
    click(s,174,180);
    started=SDL_GetTicks();
    while(!view->youtube_play_frame && SDL_GetTicks()-started<5000) pump(s,25);
    YOUTUBE_CHECK(view->youtube_play_frame);
    if(getenv("RADIO_YOUTUBE_TEST_VIDEO")) {
        uint32_t intervals[350]={0};
        unsigned previous_count=view->youtube_frames, samples=0;
        uint32_t began=SDL_GetTicks(),last=began;
        while(view->youtube_state!=YOUTUBE_PLAYER_ENDED && SDL_GetTicks()-began<24000) {
            pump(s,5);
            if(view->youtube_frames!=previous_count && samples<sizeof(intervals)/sizeof(*intervals)) {
                previous_count=view->youtube_frames;
                uint32_t now=SDL_GetTicks();
                unsigned at=samples++;
                while(at && intervals[at-1]>now-last) {
                    intervals[at]=intervals[at-1];
                    --at;
                }
                intervals[at]=now-last;
                last=now;
            }
        }
        YOUTUBE_CHECK(samples && view->youtube_state==YOUTUBE_PLAYER_ENDED);
        printf("YOUTUBE_VIDEO_SIM width=%u frames=%u elapsed_ms=%u p95_ms=%u max_gap_ms=%u\n",
               view->frame.header.w,view->youtube_frames,SDL_GetTicks()-began,
               intervals[(samples*95+99)/100-1],view->youtube_frame_gap);
        browser_view_stop(view,lv_tick_get());
        while(s->view.page==PAGE_BROWSER && SDL_GetTicks()-began<30000) pump(s,25);
        YOUTUBE_CHECK(s->view.page==PAGE_SETTINGS && !s->player.owned && !view->root);
        app_runtime_bind_youtube(&s->application,(youtube_search_port_t){0});
        return 0;
    }
    if(profile) {
        click(s,174,180);
        started=SDL_GetTicks();
        while(view->youtube_state!=YOUTUBE_PLAYER_PAUSED && SDL_GetTicks()-started<5000) pump(s,25);
        YOUTUBE_CHECK(view->youtube_state==YOUTUBE_PLAYER_PAUSED);
        click(s,174,180);
        started=SDL_GetTicks();
        while(view->youtube_state!=YOUTUBE_PLAYER_PLAYING && SDL_GetTicks()-started<5000) pump(s,25);
        YOUTUBE_CHECK(view->youtube_state==YOUTUBE_PLAYER_PLAYING);
        pump(s,2100);
        click(s,174,180);
        started=SDL_GetTicks();
        while(view->youtube_state!=YOUTUBE_PLAYER_ERROR && SDL_GetTicks()-started<5000) pump(s,25);
        YOUTUBE_CHECK(view->youtube_state==YOUTUBE_PLAYER_ERROR);
        char *report=support_report_collect("0123456789abcdef0123456789abcdef");
        bool retained=report && strstr(report,"YOUTUBE_IFRAME_ERROR attempt=1 code=5") &&
            strstr(report,"YOUTUBE_TRANSITION attempt=1 state=6") &&
            strstr(report,"YOUTUBE_TRANSITION attempt=1 state=5") &&
            strstr(report,"YOUTUBE_FRAMES attempt=1") && strstr(report,"YOUTUBE_MEDIA attempt=1");
        free(report);
        YOUTUBE_CHECK(retained);
    }
    click(s,48,32);
    YOUTUBE_CHECK(!view->youtube_visible && !strcmp(lv_textarea_get_text(view->address),"musica"));
    YOUTUBE_CHECK(view->observed.process_id==pid && s->player.owned);
    click(s,910,180);
    YOUTUBE_CHECK(fixture.searches==2 && view->youtube_waiting);
    click(s,150,32);
    fixture.result=(youtube_search_result_t){.state=YOUTUBE_FOUND,.video_id="dQw4w9WgXcQ"};
    started=SDL_GetTicks();
    while(s->view.page==PAGE_BROWSER && SDL_GetTicks()-started<8000) pump(s,25);
    YOUTUBE_CHECK(fixture.cancels==1 && s->view.page==PAGE_SETTINGS && !s->player.owned && !view->root);
    YOUTUBE_CHECK(player_request(&s->player,RADIO_FM,0,lv_tick_get()));
    pump(s,300);
    click(s,350,400);
    started=SDL_GetTicks();
    while((!view->observed.active || !view->observed.youtube_ready) && SDL_GetTicks()-started<12000) pump(s,25);
    YOUTUBE_CHECK(view->observed.youtube_ready && s->player.owned && s->player.source==RADIO_FM);
    app_runtime_browser_activity(&s->application,true,lv_tick_get()-60000);
    started=SDL_GetTicks();
    while((!view->youtube_suspended || view->observed.active) && SDL_GetTicks()-started<8000) pump(s,25);
    YOUTUBE_CHECK(view->youtube_suspended && !view->observed.active && s->player.owned && s->player.source==RADIO_FM);
    click(s,170,182);
    started=SDL_GetTicks();
    while((!view->observed.active || !view->observed.youtube_ready) && SDL_GetTicks()-started<12000) pump(s,25);
    YOUTUBE_CHECK(view->observed.active && view->observed.youtube_ready && s->player.owned);
    YOUTUBE_CHECK(kill(view->observed.process_id,SIGKILL)==0);
    started=SDL_GetTicks();
    while((!view->youtube_suspended || view->observed.active) && SDL_GetTicks()-started<8000) pump(s,25);
    YOUTUBE_CHECK(view->youtube_suspended && !view->observed.active && s->player.owned && s->player.source==RADIO_FM);
    click(s,48,32);
    pump(s,100);
    YOUTUBE_CHECK(s->view.page==PAGE_SETTINGS && !view->root && s->player.owned && s->player.source==RADIO_FM);
    app_runtime_bind_youtube(&s->application,(youtube_search_port_t){0});
    puts("YOUTUBE_UI PASS cold search, playback, warm Back, stale result, idle expiry, crash and Stop");
    return 0;
}

#undef YOUTUBE_CHECK

int main(int argc, char **argv)
{
    bool testing=argc==3 && strcmp(argv[1],"--self-test")==0;
    bool fault_testing=argc==3 && strcmp(argv[1],"--fault-test")==0;
    bool cd_testing=argc==3 && strcmp(argv[1],"--cd-test")==0;
    bool sd_testing=argc==3 && strcmp(argv[1],"--sd-test")==0;
    bool bt_testing=argc==3 && strcmp(argv[1],"--bt-test")==0;
    bool camera_testing=argc==3 && strcmp(argv[1],"--camera-test")==0;
    bool microphone_testing=argc==3 && strcmp(argv[1],"--microphone-test")==0;
    bool browser_testing=argc==3 && strcmp(argv[1],"--browser-test")==0;
    bool youtube_testing=argc==2 && strcmp(argv[1],"--youtube-test")==0;
    bool intent_testing=argc==2 && strcmp(argv[1],"--intent-test")==0;
    bool r06_testing=argc==2 && strcmp(argv[1],"--r06-budget-test")==0;
    if(argc!=1 && !testing && !fault_testing && !cd_testing && !sd_testing && !bt_testing && !camera_testing && !microphone_testing && !browser_testing && !youtube_testing && !intent_testing && !r06_testing) {
        fprintf(stderr,"Usage: %s [--self-test existing-output-directory]\n",argv[0]);
        return 2;
    }
    uint64_t r06_lifecycle_write_before=r06_testing?process_write_bytes():0;
    simulator_t sim={0};
    /* Fail before calling the upstream driver if no SDL video device exists. */
    if(SDL_Init(SDL_INIT_VIDEO)!=0) { fprintf(stderr,"SDL: %s\n",SDL_GetError()); return 1; }
    lv_init();
    sim.display=lv_sdl_window_create(1024,600);
    sim.renderer=lv_sdl_window_get_renderer(sim.display);
    SDL_Window *window=SDL_RenderGetWindow(sim.renderer);
    if(!sim.renderer || !window) { fprintf(stderr,"No SDL software renderer\n"); return 1; }
    sim.window_id=SDL_GetWindowID(window);
    lv_sdl_window_set_title(sim.display,"Radio4G 0.4.0 - SIMULAZIONE PC (nessun audio reale)");
    lv_sdl_window_set_resizeable(sim.display,false);
    lv_indev_t *mouse=lv_sdl_mouse_create();
    lv_indev_set_display(mouse,sim.display);
    resources_init(&sim.resources);
    player_init(&sim.player,mock_audio_port(&sim.mock));
    player_bind_resources(&sim.player,&sim.resources);
    controls_init(&sim.controls);
    app_runtime_init(&sim.application,&sim.player,&sim.controls,&sim.resources);
    radio_view_init(&sim.view,&sim.application,mock_catalog());
    if(argc==1 || bt_testing) {
        sim.bluetooth_started=bluetooth_init(&sim.bluetooth,mock_bluetooth_io(&sim.bluetooth_mock));
        radio_view_network_state(&sim.view,NULL,NULL,&sim.bluetooth.state);
        app_runtime_bind_bluetooth(&sim.application,bluetooth_port(&sim.bluetooth));
        sim.view.dirty=true;
    }
    web_catalog_open(&sim.web,getenv("RADIO_WEB_CATALOG"));
    if(!testing && !fault_testing && !cd_testing) { sim.view.web=&sim.web; sim.application.ports.web=&sim.web; sim.application.ports.web_select=web_catalog_select; sim.view.dirty=true; }
    input_init(&sim.input,radio_view_input,&sim.view);
    if(!sdl_controls_init(&sim.keys,&sim.input)) { fprintf(stderr,"SDL input mutex failed\n"); return 1; }
    SDL_SetEventFilter(event_filter,&sim);
    printf("Radio4G U04: LVGL 9.3.0, SDL %s, software RGB565, simulated audio only\n",SDL_GetCurrentVideoDriver());
    fflush(stdout);
    int result=0;
    if(r06_testing) result=r06_budget_test(&sim);
    else if(intent_testing) result=ui_intent_test(&sim);
    else if(testing) result=self_test(&sim,argv[2]);
    else if(fault_testing) result=fault_test(&sim,argv[2]);
    else if(cd_testing) result=cd_test(&sim,argv[2]);
    else if(sd_testing) result=sd_test(&sim,argv[2]);
    else if(bt_testing) result=bluetooth_test(&sim,argv[2]);
    else if(camera_testing) result=camera_test(&sim,argv[2]);
    else if(microphone_testing) result=microphone_test(&sim,argv[2]);
    else if(browser_testing) result=browser_test(&sim,argv[2]);
    else if(youtube_testing) result=youtube_test(&sim);
    else while(!atomic_load(&quit_requested)) step(&sim);
    player_stop(&sim.player,lv_tick_get());
    browser_view_stop(&sim.view.browser,lv_tick_get());
    uint32_t browser_stop_at=lv_tick_get();
    while(lv_tick_get()-browser_stop_at<8000) {
        browser_snapshot_t snapshot=app_runtime_browser_snapshot(&sim.application,lv_tick_get());
        if(!snapshot.active && !snapshot.operation.stopping) break;
        SDL_Delay(5);
    }
    if(!browser_view_cleanup(&sim.view.browser)) result=1;
    if(sim.view.page==PAGE_BROWSER) sim.view.page=PAGE_SETTINGS;
    SDL_SetEventFilter(NULL,NULL);
    lv_indev_enable(mouse,false);
    while(sim.player.status==PLAYER_STOPPING) {
        player_poll(&sim.player,lv_tick_get());
        radio_view_refresh(&sim.view);
        lv_timer_handler();
        SDL_Delay(5);
    }
    bool released=!sim.player.owned;
    if(sim.bluetooth_started && !bluetooth_close(&sim.bluetooth)) result=1;
    if(!released && result==0) result=1;
    sdl_controls_destroy(&sim.keys);
    if(!app_runtime_browser_destroy(&sim.application)) result=1;
    if(!radio_view_destroy(&sim.view)) result=1;
    web_catalog_close(&sim.web);
    lv_indev_delete(mouse);
    lv_display_delete(sim.display);
    lv_sdl_quit();
    lv_deinit();
    if(r06_testing) {
        uint64_t after=process_write_bytes();
        if(after==UINT64_MAX || r06_lifecycle_write_before==UINT64_MAX ||
           after<r06_lifecycle_write_before) result=1;
        else {
            printf("R06_APP_IO lifecycle_write_bytes=%llu\n",
                   (unsigned long long)(after-r06_lifecycle_write_before));
            if(after!=r06_lifecycle_write_before) result=1;
        }
    }
    puts(released?"SIM_CLEANUP_OK: audio release confirmed, display released":
                  "SIM_CLEANUP_FAILED: audio release not confirmed");
    return result;
}
