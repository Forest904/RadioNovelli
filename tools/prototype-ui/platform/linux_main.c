#define _POSIX_C_SOURCE 200809L
#include "browser/audio.h"
#include "platform/linux_display.h"
#include "platform/linux_touch.h"
#include "platform/linux_controls.h"
#include "services/mock_audio.h"
#include "services/mock_catalog.h"
#include "platform/linux_audio.h"
#include "platform/dab_catalog.h"
#include "platform/web_audio.h"
#include "platform/cd_audio.h"
#include "services/web_decode.h"
#include "services/sd_decode.h"
#include "platform/fm_scan.h"
#include "platform/linux_wifi.h"
#include "platform/linux_bluetooth.h"
#include "platform/bt_output.h"
#include "platform/board_port.h"
#include "platform/bounded_command.h"
#include "ui/view.h"
#include "ui/microphone_view.h"
#include "camera/client.h"
#include "ui/touch_probe.h"
#include "platform/time_status.h"
#include "platform/time_runner.h"
#include "platform/network_runner.h"
#include "platform/persistent_state.h"
#include "platform/station_cache.h"
#include "platform/preferences_writer.h"
#include "device_identity.h"
#include "platform/cellular_linux.h"
#include "core/resources.h"
#include "application/runtime.h"
#include "application/runner.h"
#include "application/async_audio.h"
#include <signal.h>
#include <stdatomic.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <glob.h>
#include <fcntl.h>
#include <unistd.h>

static volatile sig_atomic_t stopping;
static atomic_bool backlight_failed;
static uint32_t shutdown_notice_at;
static void stop_signal(int sig) { (void)sig; stopping=1; }
typedef struct {
    radio_view_t *view;
    linux_touch_t *touch;
    char backlight[256];
    unsigned maximum;
    uint32_t last_activity;
    bool dimmed, wake_pending;
    app_runner_t *brightness_runner;
} display_policy_t;
static display_policy_t display_policy;
static uint32_t tick(void);
static bool emergency_audio_safe(void)
{
    const board_control_t controls[]={BOARD_AMP_UNMUTE,BOARD_AMP_FAULT,BOARD_AMP_POWER,
        BOARD_SPEAKER_L,BOARD_SPEAKER_R,BOARD_TUNER_POWER,BOARD_TUNER_ENABLE,BOARD_TUNER_RESET};
    const unsigned values[]={0,1,0,0,0,0,0,1};
    bool good=true;
    for(unsigned i=0;i<sizeof(controls)/sizeof(*controls);++i) {
        if(!board_request(controls[i],values[i])) good=false;
        const struct timespec pause={0,100000000};
        nanosleep(&pause,NULL);
        unsigned observed;
        if(!board_read(controls[i],&observed) || observed!=values[i]) good=false;
    }
    printf("UI_EMERGENCY_AUDIO_SAFE confirmed=%u\n",good);
    return good;
}
static bool backlight_set(display_policy_t *d,unsigned percent)
{
    unsigned level=percent*d->maximum/100;
    char value[24]; int length=snprintf(value,sizeof(value),"%u\n",level);
    int fd=open(d->backlight,O_WRONLY|O_CLOEXEC);
    bool good=fd>=0 && write(fd,value,(size_t)length)==length;
    if(fd>=0) close(fd);
    if(!good) { perror("UI_BACKLIGHT_WRITE"); atomic_store(&backlight_failed,true); }
    else printf("UI_BACKLIGHT requested=%u level=%u zero_still_lit=1\n",percent,level);
    return good;
}
static app_event_kind_t brightness_dispatch(void *context,const app_command_t *command,
                                            uint64_t *token)
{
    (void)token;
    if(command->kind==APP_SHUTDOWN || command->kind==APP_STOP)
        return APP_EVENT_RELEASED;
    if(command->kind!=APP_BRIGHTNESS) return APP_EVENT_FAILED;
    return backlight_set(context,(unsigned)command->value)?APP_EVENT_OBSERVED:APP_EVENT_FAILED;
}
static bool audio_controls_dispatch(void *context,unsigned volume,bool muted)
{ return linux_audio_controls(context,volume,muted); }
static bool backlight_request(display_policy_t *d,unsigned percent)
{
    if(!d->brightness_runner) return false;
    return app_runner_submit(d->brightness_runner,APP_BRIGHTNESS,(int32_t)percent,0,NULL)==APP_ACCEPTED;
}
static bool backlight_open(display_policy_t *d)
{
    glob_t paths={0};
    int result=glob("/sys/class/backlight/*/brightness",0,NULL,&paths);
    if(result || paths.gl_pathc!=1) { globfree(&paths); fprintf(stderr,"UI_BACKLIGHT_NOT_UNIQUE\n"); return false; }
    snprintf(d->backlight,sizeof(d->backlight),"%s",paths.gl_pathv[0]);
    globfree(&paths);
    char max_path[280]; snprintf(max_path,sizeof(max_path),"%.*smax_brightness",
        (int)(strlen(d->backlight)-strlen("brightness")),d->backlight);
    FILE *file=fopen(max_path,"r");
    bool good=file && fscanf(file,"%u",&d->maximum)==1 && d->maximum>0 && d->maximum<=100000;
    if(file) fclose(file);
    if(!good) fprintf(stderr,"UI_BACKLIGHT_MAX_INVALID\n");
    return good;
}
static void display_change(void *context,unsigned brightness,unsigned timeout_seconds)
{
    display_policy_t *d=context;
    d->last_activity=tick();
    if(!d->dimmed && d->view->controls->power==CONTROL_AWAKE) (void)backlight_request(d,brightness);
    printf("UI_DISPLAY_SETTINGS brightness=%u timeout_s=%u volatile=1\n",brightness,timeout_seconds);
}
static void touch_activity(void *context)
{
    display_policy_t *d=context;
    d->last_activity=tick();
    if(d->view->controls->power==CONTROL_STANDBY) {
        d->touch->consume_until_release=true;
        d->wake_pending=true;
        printf("UI_WAKE_REQUEST touch=consumed\n");
    } else if(d->dimmed) {
        d->touch->consume_until_release=true;
        d->dimmed=false;
        (void)backlight_request(d,d->view->brightness);
        printf("UI_DISPLAY_WAKE touch=consumed audio=unchanged\n");
    }
}
static void probe_report(const char *event, int value)
{
    printf("UI_PROBE %s=%d\n",event,value);
}
static void control_action(void *context, input_action_t action, int value, uint32_t now)
{
    display_policy_t *d=context;
    radio_view_t *v=d->view;
    if((action==INPUT_POWER_SHORT || action==INPUT_POWER_LONG) && microphone_view_blocks(v)) {
        v->microphone_power_request=(unsigned)action+1;
        microphone_view_stop(v);
        return;
    }
    if((action==INPUT_POWER_SHORT || action==INPUT_POWER_LONG) &&
       (v->camera_request || (v->camera_available &&
        (v->camera_status.state==CAM_CAPTURE || v->camera_status.state==CAM_SAVE ||
         v->camera_status.state==CAM_PREVIEW)))) {
        v->camera_request=0; v->camera_power_request=(unsigned)action+1;
        if(v->camera_command) (void)v->camera_command(v->camera_context,
            v->camera_status.state==CAM_PREVIEW?CAM_PREVIEW_STOP:CAM_CANCEL,0);
        return;
    }
    d->last_activity=now;
    if(v->controls->power==CONTROL_STANDBY) {
        if(action==INPUT_POWER_SHORT) { d->wake_pending=true; printf("UI_WAKE_REQUEST power=short\n"); return; }
        if(action!=INPUT_POWER_LONG) return;
    }
    if(v->controls->power==CONTROL_SHUTDOWN_PREVIEW) return;
    if(d->dimmed && action!=INPUT_POWER_SHORT && action!=INPUT_POWER_LONG) {
        d->dimmed=false; (void)backlight_request(d,v->brightness);
        printf("UI_DISPLAY_WAKE control=consumed audio=unchanged\n");
        return;
    }
    radio_view_input(v,action,value,now);
    if(v->controls->power==CONTROL_SHUTDOWN_PREVIEW) {
        d->wake_pending=false;
        d->dimmed=false;
        (void)backlight_request(d,v->brightness);
        printf("UI_SHUTDOWN_PREPARE player=%u owned=%u queued=%u\n",v->player->status,v->player->owned,v->player->queued);
        radio_view_refresh(v);
        lv_timer_handler();
        /* Continue polling player and scanner while the notice is visible. */
        shutdown_notice_at=tick();
    }
    if(v->controls->power==CONTROL_STANDBY) {
        d->wake_pending=false;
        d->dimmed=false;
        d->touch->consume_until_release=true;
        (void)backlight_request(d,0);
        printf("UI_STANDBY player=%u owned=%u queued=%u\n",v->player->status,v->player->owned,v->player->queued);
    }
    const char *names[]={"navigate","volume","mute","power-short","power-long"};
    printf("UI_INPUT action=%s delta=%d volume=%u muted=%u power=%u page=%u focus_fm=%u focus_sd=%u\n",
           names[action],value,v->controls->volume,v->controls->muted,v->controls->power,
           v->page,v->focus[RADIO_FM],v->focus[RADIO_SD]);
}
static uint32_t tick(void)
{
    struct timespec now;
    clock_gettime(CLOCK_MONOTONIC,&now);
    return (uint32_t)((uint64_t)now.tv_sec*1000+now.tv_nsec/1000000);
}
static bool cd_view_command(void *context,cd_command_t command)
{ return cd_audio_command(context,command); }
static cd_snapshot_t cd_view_snapshot(void *context)
{ return cd_audio_snapshot(context); }
static bool sd_view_command(void *context,cd_command_t command) { return sd_audio_command(context,command); }
static sd_play_snapshot_t sd_view_snapshot(void *context) { return sd_audio_snapshot(context); }
typedef struct {
    resource_arbiter_t *resources;
    sd_catalog_t *catalog;
    sd_audio_t *audio;
    uint64_t token,generation;
    uint32_t start_revision;
    bool pending;
} sd_gate_t;
static void sd_gate_start(sd_gate_t *gate)
{
    resource_grant_t grant=resources_request(gate->resources,SERVICE_SD,
        gate->generation,RESOURCE_SD,true);
    if(grant.result!=RESOURCE_GRANTED) return;
    gate->token=grant.token; gate->pending=false;
    gate->start_revision=sd_catalog_snapshot(gate->catalog).revision;
    sd_catalog_scan(gate->catalog);
}
static void sd_gate_scan(void *context)
{
    sd_gate_t *gate=context;
    if(gate->token || gate->pending) return;
    ++gate->generation;
    if(!gate->generation) ++gate->generation;
    gate->pending=true;
    sd_gate_start(gate);
}
static void sd_gate_cancel(void *context)
{
    sd_gate_t *gate=context;
    if(gate->pending) {
        resources_cancel_pending(gate->resources,SERVICE_SD,gate->generation);
        gate->pending=false;
    }
    if(gate->token) sd_catalog_cancel(gate->catalog);
}
static bool sd_gate_command(void *context,cd_command_t command)
{ return sd_view_command(((sd_gate_t *)context)->audio,command); }
static sd_play_snapshot_t sd_gate_snapshot(void *context)
{ return sd_view_snapshot(((sd_gate_t *)context)->audio); }
static void sd_gate_poll(sd_gate_t *gate)
{
    if(gate->pending) sd_gate_start(gate);
    if(!gate->token) return;
    sd_snapshot_t state=sd_catalog_snapshot(gate->catalog);
    if(state.revision==gate->start_revision || state.state==SD_SCANNING ||
       atomic_load(&gate->catalog->refresh)) return;
    (void)resources_release_request(gate->resources,SERVICE_SD,gate->token);
    (void)resources_release_confirm(gate->resources,SERVICE_SD,gate->token);
    gate->token=0;
}
typedef struct {
    resource_arbiter_t *resources;
    network_runner_t *runner;
    uint64_t token,generation;
} network_gate_t;
static bool network_gate_begin(network_gate_t *gate)
{
    if(gate->token) return true;
    resource_grant_t grant=resources_request(gate->resources,SERVICE_NETWORK,
        ++gate->generation,RESOURCE_NETWORK_CONTROL,true);
    if(grant.result!=RESOURCE_GRANTED) {
        resources_cancel_pending(gate->resources,SERVICE_NETWORK,gate->generation);
        return false;
    }
    gate->token=grant.token; return true;
}
static void network_gate_poll(network_gate_t *gate)
{
    network_snapshot_t state=network_runner_snapshot(gate->runner);
    if(!gate->token && (state.cellular_running || state.wifi_running || state.pending))
        (void)network_gate_begin(gate);
    if(!gate->token || state.pending || state.cellular_running || state.cellular.busy ||
       state.wifi_running || state.wifi.busy) return;
    (void)resources_release_request(gate->resources,SERVICE_NETWORK,gate->token);
    if(state.cellular_fault || state.wifi_fault)
        (void)resources_uncertain(gate->resources,SERVICE_NETWORK,gate->token);
    else (void)resources_release_confirm(gate->resources,SERVICE_NETWORK,gate->token);
    gate->token=0;
}
static bool network_gate_wifi(void *context,wifi_action_t action,const wifi_network_t *network,const char *secret)
{
    network_gate_t *gate=context;
    if(!network_gate_begin(gate)) return false;
    bool accepted=network_runner_wifi(gate->runner,action,network,secret);
    if(!accepted) network_gate_poll(gate);
    return accepted;
}
static bool network_gate_cell(void *context,cellular_action_t action,const char *value)
{
    network_gate_t *gate=context;
    if(!network_gate_begin(gate)) return false;
    bool accepted=network_runner_cell(gate->runner,action,value);
    if(!accepted) network_gate_poll(gate);
    return accepted;
}
static void confirmed_release(resource_arbiter_t *resources,resource_service_t service,uint64_t *token)
{
    if(!*token) return;
    (void)resources_release_request(resources,service,*token);
    (void)resources_release_confirm(resources,service,*token);
    *token=0;
}
typedef struct {
    resource_arbiter_t *resources;
    camera_client_t *camera;
    radio_view_t *view;
    player_t *player;
    uint64_t token,generation;
    uint32_t serial;
    unsigned operation,id;
    bool pending;
} archive_gate_t;
static bool archive_gate_command(void *context,unsigned operation,unsigned id)
{
    archive_gate_t *gate=context;
    if(!gate->camera || (operation!=CAM_LOAD && operation!=CAM_DELETE)) return false;
    gate->operation=operation; gate->id=id; gate->pending=true;
    ++gate->generation; if(!gate->generation) ++gate->generation;
    return true;
}
static bool camera_intent(void *context,unsigned operation,unsigned id)
{
    archive_gate_t *gate=context;
    if(operation==CAM_LOAD || operation==CAM_DELETE)
        return archive_gate_command(context,operation,id);
    if(operation==CAM_SCENE || operation==CAM_PATTERN) {
        if(!gate->camera || !gate->view || gate->view->camera_request) return false;
        gate->view->camera_request=operation;
        gate->view->camera_wait_at=tick();
        player_stop(gate->player,gate->view->camera_wait_at);
        gate->view->dirty=true;
        return true;
    }
    if(operation==CAM_CANCEL || operation==CAM_FINISH) {
        if(gate->view) { gate->view->camera_request=0; gate->view->dirty=true; }
    }
    return gate->camera && camera_client_command(gate->camera,operation,id);
}
static void archive_gate_poll(archive_gate_t *gate)
{
    if(gate->token) {
        pthread_mutex_lock(&gate->camera->mutex);
        bool finished=!gate->camera->queued && gate->camera->acknowledged>=gate->serial;
        pthread_mutex_unlock(&gate->camera->mutex);
        if(!finished) return;
        (void)resources_release_request(gate->resources,SERVICE_GALLERY,gate->token);
        (void)resources_release_confirm(gate->resources,SERVICE_GALLERY,gate->token);
        gate->token=0;
    }
    if(!gate->pending) return;
    resource_grant_t grant=resources_request(gate->resources,SERVICE_GALLERY,
        gate->generation,gate->operation==CAM_LOAD?RESOURCE_P4_READ:RESOURCE_P4,true);
    if(grant.result!=RESOURCE_GRANTED) return;
    gate->token=grant.token;
    if(camera_client_command(gate->camera,gate->operation,gate->id)) {
        pthread_mutex_lock(&gate->camera->mutex);
        gate->serial=gate->camera->serial;
        pthread_mutex_unlock(&gate->camera->mutex);
        gate->pending=false;
    } else {
        confirmed_release(gate->resources,SERVICE_GALLERY,&gate->token);
    }
}
typedef struct {
    resource_arbiter_t *resources;
    mic_service_t *microphone;
    uint64_t token,generation;
    unsigned revision;
    bool pending;
} microphone_archive_gate_t;
static bool microphone_archive_refresh(void *context)
{
    microphone_archive_gate_t *gate=context;
    if(!gate->microphone) return false;
    gate->pending=true;
    ++gate->generation; if(!gate->generation) ++gate->generation;
    return true;
}
static void microphone_archive_poll(microphone_archive_gate_t *gate)
{
    if(gate->token) {
        mic_snapshot_t snapshot=mic_snapshot(gate->microphone);
        if(snapshot.busy || snapshot.revision==gate->revision) return;
        (void)resources_release_request(gate->resources,SERVICE_MIC_ARCHIVE,gate->token);
        if(snapshot.safe) (void)resources_release_confirm(gate->resources,SERVICE_MIC_ARCHIVE,gate->token);
        else (void)resources_uncertain(gate->resources,SERVICE_MIC_ARCHIVE,gate->token);
        gate->token=0;
    }
    if(!gate->pending) return;
    resource_grant_t grant=resources_request(gate->resources,SERVICE_MIC_ARCHIVE,
        gate->generation,RESOURCE_P4_READ,true);
    if(grant.result!=RESOURCE_GRANTED) return;
    gate->token=grant.token;
    gate->revision=mic_snapshot(gate->microphone).revision;
    if(mic_command(gate->microphone,MIC_REFRESH,0,0,0,0)) gate->pending=false;
    else confirmed_release(gate->resources,SERVICE_MIC_ARCHIVE,&gate->token);
}
static time_status_t ui_time_read(void *context)
{
    time_runner_t *runner=context;
    if(!runner) return (time_status_t){0};
    (void)time_runner_submit(runner,APP_TIME_READ,0);
    return time_runner_snapshot(runner).status;
}
static bool ui_time_set(void *context,const char *value,time_status_t *status)
{
    time_runner_t *runner=context;
    bool accepted=time_runner_set(runner,value)==APP_ACCEPTED;
    *status=time_runner_snapshot(runner).status;
    return accepted;
}
static bool ui_time_attest(void *context,time_status_t *status)
{
    time_runner_t *runner=context;
    bool accepted=time_runner_submit(runner,APP_TIME_ATTEST,0)==APP_ACCEPTED;
    *status=time_runner_snapshot(runner).status;
    return accepted;
}
static bool ui_time_network(void *context,time_status_t *status)
{
    time_runner_t *runner=context;
    bool accepted=time_runner_submit(runner,APP_TIME_NETWORK,0)==APP_ACCEPTED;
    *status=time_runner_snapshot(runner).status;
    return accepted;
}
static bool ui_time_zone(void *context,unsigned zone)
{ return time_runner_submit(context,APP_TIME_ZONE,zone)==APP_ACCEPTED; }

int main(int argc, char **argv)
{
    if(argc==2 && !strcmp(argv[1],"--device-identity")) { puts(RADIO_DEVICE_IDENTITY); return 0; }
    if(argc==3 && !strcmp(argv[1],"--station-cache-info") &&
       (!strcmp(argv[2],"fm") || !strcmp(argv[2],"dab"))) {
        static station_cache_t info;
        station_kind_t kind=!strcmp(argv[2],"fm")?STATION_FM:STATION_DAB;
        station_cache_status_t result=station_cache_load("/persist/radio4g-data/v1",kind,&info);
        printf("STATION_CACHE_INFO kind=%u status=%u generation=%llu count=%u utc=%llu mono=%llu boot=%s reception_verified=0\n",
            kind,result,(unsigned long long)info.generation,info.count,
            (unsigned long long)info.utc_seconds,(unsigned long long)info.monotonic_seconds,info.boot_id);
        return result==CACHE_VALID?0:1;
    }
    if(argc==2 && !strcmp(argv[1],"--storage-check")) {
        bool ready=radio_media_ready(); printf("RADIO4G_MEDIA_READY %u\n",ready); return ready?0:1;
    }
    if(argc==2 && !strcmp(argv[1],"--camera-api")) { puts("radio4g-camera-v1"); return 0; }
    if(argc==2 && !strcmp(argv[1],"--microphone-api")) { puts("radio4g-microphone-v1"); return 0; }
    if(argc==2 && !strcmp(argv[1],"--browser-api")) { puts("radio4g-browser-v2"); return 0; }
    if(argc==2 && !strcmp(argv[1],"--time-status")) {
        time_status_t status; time_status_read(&status);
        printf("UI_TIME_STATUS os=%s rtc=%s source=%s validity=%s error=%s https_trusted=%u\n",
            status.os,status.rtc,status.source,status.validity,status.error,status.trusted);
        return 0;
    }
    if(argc==3 && !strcmp(argv[1],"--time-set")) {
        time_status_t status; bool okay=time_set_manual(argv[2],&status);
        printf("UI_TIME_SET_CLI success=%u os=%s rtc=%s error=%s\n",okay,status.os,status.rtc,status.error);
        return okay?0:1;
    }
    if(argc==2 && !strcmp(argv[1],"--time-sync")) {
        if(!time_network_start()) return 1;
        for(unsigned i=0;i<75 && time_network_state()==1;i++) {
            const struct timespec pause={0,200000000}; nanosleep(&pause,NULL);
        }
        if(time_network_state()!=2) {
            time_status_t status; time_status_read(&status);
            printf("UI_TIME_NETWORK_CLI success=0 error=%s\n",status.error);
            return 1;
        }
        bool attested=time_manual_ready() && web_attest_network_time_current()==0;
        time_network_finished(attested);
        time_status_t status; time_status_read(&status);
        printf("UI_TIME_NETWORK_CLI success=%u os=%s rtc=%s source=%s error=%s\n",
            attested,status.os,status.rtc,status.source,status.error);
        return attested?0:1;
    }
    if(argc>=4 && !strcmp(argv[1],"--bt-run")) {
        char *end; unsigned long seconds=strtoul(argv[2],&end,10);
        if(!argv[2][0] || *end || seconds<1 || seconds>20) return 2;
        /* bluetoothctl can exit 0 after a failure, or report InProgress while
         * BlueZ finishes the link. Check the actual device state either way. */
        if(argc==8 && !strcmp(argv[3],"bluetoothctl") && !strcmp(argv[4],"--timeout") &&
           !strcmp(argv[6],"connect")) {
            int connect_result=bounded_command((unsigned)seconds,&argv[3]);
            char *info[]={"bluetoothctl","--timeout","3","info",argv[7],NULL};
            if(!bounded_command_expect(5,info,"Connected: yes")) return 0;
            return connect_result?connect_result:1;
        }
        return bounded_command((unsigned)seconds,&argv[3]);
    }
    if(argc==4 && !strcmp(argv[1],"--sd-decode")) return sd_decode(atoi(argv[2]),strtoull(argv[3],NULL,10));
    if(argc==3 && !strcmp(argv[1],"--web-decode")) return web_decode(argv[2]);
    if(argc==3 && !strcmp(argv[1],"--web-trust-time")) return web_trust_time(argv[2]);
    if(argc==2 && strcmp(argv[1],"--version")==0) {
        puts("Radio4G U12 FM RDS same-tune candidate (U27 r16 base)");
        return 0;
    }
    bool probing=argc==5 && strcmp(argv[4],"--touch-probe")==0;
    bool fm_real=(argc==5 && strcmp(argv[4],"--fm-real")==0) ||
                 (argc==4 && strcmp(argv[3],"persistent")==0);
    if(argc!=4 && !probing && !fm_real) {
        fprintf(stderr,"Usage: %s /dev/fb0 /dev/input/eventN seconds(1..600)|persistent [--touch-probe|--fm-real]\n",argv[0]);
        return 2;
    }
    char *end;
    unsigned long seconds=strtoul(argv[3],&end,10);
    bool persistent=strcmp(argv[3],"persistent")==0;
    radio_preferences_t preferences,committed_preferences;
    radio_preferences_default(&preferences);
    bool preferences_loaded=persistent && radio_preferences_load("/persist/radio4g-data/v1",&preferences);
    committed_preferences=preferences;
    time_set_timezone(preferences.timezone);
    if(!persistent && (!argv[3][0] || *end || seconds<1 || seconds>600)) return 2;
    if(persistent && probing) return 2;
    struct sigaction action={0};
    action.sa_handler=stop_signal;
    sigemptyset(&action.sa_mask);
    sigaction(SIGINT,&action,NULL);
    sigaction(SIGTERM,&action,NULL);
    sigaction(SIGHUP,&action,NULL);
    action.sa_handler=SIG_IGN;
    sigaction(SIGPIPE,&action,NULL);
    setvbuf(stdout,NULL,_IOLBF,0);
    lv_init();
    lv_tick_set_cb(tick);
    linux_display_t display;
    linux_touch_t touch;
    if(!linux_display_open(&display,argv[1])) { lv_deinit(); return 1; }
    if(!linux_touch_open(&touch,argv[2],display.display)) {
        linux_display_close(&display); lv_deinit(); return 1;
    }
    memset(&display_policy,0,sizeof(display_policy));
    if(!backlight_open(&display_policy)) {
        linux_touch_close(&touch); linux_display_close(&display); lv_deinit(); return 1;
    }
    mock_audio_t mock;
    linux_audio_t real_audio;
    web_audio_t web_audio;
    cd_audio_t cd_audio;
    static sd_catalog_t sd_catalog;
    static dab_catalog_t dab_catalog;
    sd_audio_t sd_audio;
    player_t player;
    controls_t controls;
    input_t input;
    linux_controls_t keys;
    radio_view_t view={0};
    touch_probe_t probe;
    fm_scan_t scan;
    linux_wifi_t wifi;
    linux_wifi_init(&wifi);
    cellular_linux_t cellular; cellular_linux_init(&cellular,&wifi);
    if(persistent && !probing) printf("U27_PREFERENCES loaded=%u\n",preferences_loaded);
    bluetooth_t bluetooth;
    linux_bluetooth_t bluetooth_linux;
    bool bluetooth_started=bluetooth_init(&bluetooth,linux_bluetooth_io(&bluetooth_linux));
    radio_catalog_t catalog=*mock_catalog();
    const char *dab_path=getenv("RADIO_DAB_CATALOG");
    char dab_bundle_path[256];
    if(!dab_path && persistent) {
        FILE *root=fopen("/run/radio4g-app-root","r");
        if(root) {
            char folder[200];
            if(fgets(folder,sizeof(folder),root)) {
                folder[strcspn(folder,"\r\n")]=0;
                snprintf(dab_bundle_path,sizeof(dab_bundle_path),"%s/dab-catalog.tsv",folder);
                dab_path=dab_bundle_path;
            }
            fclose(root);
        }
    }
    if(!dab_path) dab_path=persistent?"/persist/app/dab-catalog.tsv":"/run/dab-catalog.tsv";
    bool dab_loaded=fm_real && !probing && dab_catalog_load(&dab_catalog,dab_path);
    if(dab_loaded) catalog.sources[RADIO_DAB]=(radio_collection_t){dab_catalog.items,dab_catalog.count};
    else catalog.sources[RADIO_DAB]=(radio_collection_t){NULL,0};
    printf("DAB_CATALOG loaded=%u count=%u\n",dab_loaded,dab_loaded?dab_catalog.count:0);
    web_catalog_t web;
    web_catalog_open(&web,getenv("RADIO_WEB_CATALOG"));
    printf("WEB_CATALOG status=%u count=%u roma=%u skipped=%u device_verified=0\n",
        web.status,web.count,web.roma_count,web.skipped);
    radio_item_t fm_items[FM_SCAN_CAPACITY];
    char fm_titles[FM_SCAN_CAPACITY][32],fm_details[FM_SCAN_CAPACITY][32];
    unsigned displayed=0;
    bool scanning=persistent && fm_real && !probing;
    fm_scan_init(&scan);
    static station_cache_t fm_cache;
    static station_cache_writer_t cache_writer;
    station_cache_writer_init(&cache_writer);
    station_cache_status_t cache_status=scanning?station_cache_load("/persist/radio4g-data/v1",STATION_FM,&fm_cache):CACHE_MISSING;
    bool have_cache=cache_status==CACHE_VALID;
    bool cache_blocked=cache_status!=CACHE_VALID && cache_status!=CACHE_MISSING;
    bool scan_enabled=!have_cache, scan_recorded=false;
    uint64_t cache_generation=have_cache?fm_cache.generation:0;
    printf("STATION_CACHE_LOAD kind=1 status=%u count=%u generation=%llu reception_verified=0\n",
        cache_status,have_cache?fm_cache.count:0,(unsigned long long)cache_generation);
    if(scanning) catalog.sources[RADIO_FM]=(radio_collection_t){fm_items,0};
    if(have_cache) {
        for(unsigned i=0;i<fm_cache.count;i++) {
            unsigned khz=fm_cache.entries[i].key;
            snprintf(fm_titles[i],sizeof(fm_titles[i]),"FM %u,%02u",khz/1000,(khz%1000)/10);
            snprintf(fm_details[i],sizeof(fm_details[i]),"%u,%02u MHz - salvata",khz/1000,(khz%1000)/10);
            fm_items[i]=(radio_item_t){fm_titles[i],fm_details[i],khz};
        }
        catalog.sources[RADIO_FM].count=displayed=fm_cache.count;
        /* This scanner has never acquired the tuner in this process. */
        atomic_store(&scan.released,true);
    }
    audio_port_t port=fm_real?linux_audio_port(&real_audio):mock_audio_port(&mock);
    /* The persistent TSV carries no unit/DB fingerprint. A matching total
     * cannot prove which service owns an index. Keep it browsable, but never
     * play a possibly different service under an inherited name. RAM lab
     * catalogs are produced by the explicit same-session diagnostic workflow. */
    if(fm_real) linux_audio_set_dab_count(&real_audio,dab_loaded && !persistent?dab_catalog.count:0);
    if(persistent && dab_loaded) fprintf(stderr,"DAB_CATALOG_PLAY_BLOCKED reason=legacy_unverified\n");
    if(fm_real) port=web_audio_port(&web_audio,port,&web,NULL);
    if(fm_real) port=cd_audio_port(&cd_audio,port,NULL);
    if(fm_real) {
        if(!sd_catalog_init(&sd_catalog)) {
            fprintf(stderr,"SD_INIT_FAILED\n");
            if(bluetooth_started) bluetooth_close(&bluetooth);
            return 1;
        }
        port=sd_audio_port(&sd_audio,port,&sd_catalog,NULL);
    }
    browser_audio_t browser_audio;
    if(fm_real) port=browser_audio_port(&browser_audio,port);
    resource_arbiter_t resources;
    resources_init(&resources);
    async_audio_t audio_executor;
    if(!async_audio_start(&audio_executor,port)) {
        fprintf(stderr,"AUDIO_EXECUTOR_START_FAILED\n");
        return 1;
    }
    player_init(&player,async_audio_port(&audio_executor));
    if(fm_real) async_audio_bind_controls(&audio_executor,audio_controls_dispatch,&real_audio);
    player_bind_resources(&player,&resources);
    uint64_t scan_token=0,scan_generation=0;
    uint64_t camera_token=0,microphone_token=0;
    uint64_t cache_token=0,cache_request_id=0,preferences_token=0;
    bool cache_pending=false;
    network_runner_t network_runner={0};
    bool network_started=network_runner_start(&network_runner,&cellular,&wifi);
    network_gate_t network_gate={.resources=&resources,.runner=network_started?&network_runner:NULL};
    sd_gate_t sd_gate={.resources=&resources,.catalog=&sd_catalog,.audio=&sd_audio};
    archive_gate_t archive_gate={.resources=&resources,.view=&view,.player=&player};
    camera_client_t *camera=NULL;
    microphone_archive_gate_t microphone_archive={.resources=&resources};
    controls_init(&controls);
    app_runtime_t application;
    app_runtime_init(&application,&player,&controls,&resources);
    if(fm_real) { controls.volume=preferences.volume; (void)async_audio_controls(&audio_executor,controls.volume,false); }
    if(probing) touch_probe_init(&probe,probe_report);
    else {
        radio_view_init(&view,&player,&controls,&catalog); view.fm_real=fm_real; view.browser_audio_enabled=fm_real; view.dirty=true;
        view.fm_cache_loaded=have_cache; view.fm_cache_error=cache_blocked;
        view.dab_legacy_unverified=persistent && dab_loaded;
        if(!getenv("RADIO_CAMERA_UNAVAILABLE")) camera=camera_client_start();
        archive_gate.camera=camera;
        view.camera_command=camera_intent; view.camera_context=&archive_gate;
        if(camera && !radio_view_camera_state(&view,&camera->status,&camera->pixels,
                                              camera->preview_number)) stopping=1;
        if(fm_real) view.microphone=mic_start(persistent);
        microphone_archive.microphone=view.microphone;
        view.microphone_refresh=microphone_archive_refresh;
        view.microphone_refresh_context=&microphone_archive;
        if(fm_real) { view.fm_rds=&real_audio.fm.rds; view.reception=&real_audio.fm.reception; }
        if(persistent) {
            view.brightness=preferences.brightness; view.timeout_seconds=preferences.timeout_seconds;
            view.timezone=preferences.timezone;
            if(preferences.last_fm_khz) view.fm_draft=preferences.last_fm_khz;
            if(preferences.radio_tab<RADIO_SOURCE_COUNT) view.radio_tab=preferences.radio_tab;
            if(preferences.music_tab<RADIO_SOURCE_COUNT) view.music_tab=preferences.music_tab;
            view.focus[RADIO_FM]=preferences.focus_fm;
            view.page=PAGE_HOME; /* Restored focus never starts playback. */
            view.resume_page=(ui_page_t)preferences.page;
            view.resume_available=preferences_loaded && preferences.page>PAGE_HOME && preferences.page<=PAGE_DETAIL;
            if(network_started && network_gate_begin(&network_gate)) {
                (void)network_runner_autoconnect(&network_runner);
                network_gate_poll(&network_gate);
            }
        }
        view.wifi_port=(wifi_port_t){&network_gate,network_gate_wifi};
        view.cellular_port=(cellular_port_t){&network_gate,network_gate_cell};
        view.bluetooth_port=bluetooth_port(&bluetooth);
        network_snapshot_t initial_network=network_runner_snapshot(&network_runner);
        radio_view_network_state(&view,network_started?&initial_network.cellular:NULL,
                                 network_started?&initial_network.wifi:NULL,
                                 bluetooth_started?&bluetooth.state:NULL);
        view.time_read=ui_time_read; view.time_set=ui_time_set; view.time_attest=ui_time_attest;
        view.time_network=ui_time_network;
        view.time_zone=ui_time_zone;
        time_status_read(&view.time_status);
        view.web=&web; view.web_real=fm_real;
        if(fm_real) view.cd=(cd_view_port_t){&cd_audio,cd_view_command,cd_view_snapshot};
        if(fm_real) { view.sd_catalog=&sd_catalog; view.sd=(sd_view_port_t){&sd_gate,
            sd_gate_command,sd_gate_snapshot,sd_gate_scan,sd_gate_cancel}; }
        /* Volatile bench shortcut: navigation/selection only, never autoplay. */
        const char *focus_id=getenv("RADIO_WEB_FOCUS_ID");
        for(unsigned i=0;focus_id && i<web.count;++i) if(!strcmp(focus_id,web.stations[i].id)) {
            (void)web_catalog_select(&web,false,i);
            view.web_page[0]=i/WEB_PAGE_SIZE;
            view.web_scroll[0]=(int32_t)(i%WEB_PAGE_SIZE)*60;
            break;
        }
    }
    display_policy.view=&view; display_policy.touch=&touch; display_policy.last_activity=tick();
    if(!probing) { touch.activity=touch_activity; touch.activity_context=&display_policy; }
    input_init(&input,control_action,&display_policy);
    if(!probing && !linux_controls_open(&keys,&input)) {
        if(network_started) (void)network_runner_close(&network_runner);
        (void)cellular_linux_close(&cellular);
        if(bluetooth_started) bluetooth_close(&bluetooth);
        radio_view_destroy(&view);
        web_catalog_close(&web);
        (void)async_audio_close(&audio_executor);
        linux_touch_close(&touch); linux_display_close(&display); lv_deinit(); return 1;
    }
    app_runner_t brightness_runner;
    bool brightness_started=app_runner_start(&brightness_runner,brightness_dispatch,&display_policy);
    if(brightness_started) display_policy.brightness_runner=&brightness_runner;
    else { atomic_store(&backlight_failed,true); stopping=1; }
    time_runner_t time_runner;
    bool time_started=time_runner_start(&time_runner,&view.time_status);
    if(time_started) view.time_context=&time_runner;
    else stopping=1;
    printf("UI_READY U25 shutdown=ordered time_source=%s time_validity=%s sd=WAV_MP3_RO cd=CDDA web=FFmpeg_HTTPS_AAC_HLS wifi=1 slider-scan=4 duration=%lu probe=%u audio=%s autoplay=off\n",probing?"probe":view.time_status.source,probing?"probe":view.time_status.validity,seconds,probing,fm_real?"fm-web-cd-sd-real":"mock");
    if(!probing) { view.display_change=display_change; view.display_context=&display_policy;
        (void)backlight_request(&display_policy,view.brightness); }
    if(scanning && scan_enabled) {
        resource_grant_t grant=resources_request(&resources,SERVICE_SCAN,++scan_generation,RESOURCE_TUNER,false);
        if(grant.result==RESOURCE_GRANTED) {
            scan_token=grant.token;
            if(!fm_scan_start(&scan)) {
                (void)resources_release_request(&resources,SERVICE_SCAN,scan_token);
                (void)resources_release_confirm(&resources,SERVICE_SCAN,scan_token);
                scan_token=0;
                fprintf(stderr,"FM_SCAN_START_FAILED\n");
            }
        }
    }
    uint32_t start=tick(),metrics_at=start,loop_max=0;
    uint32_t cd_refresh_at=0;
    uint32_t time_refresh_at=0;
    int last_network_state=0;
    bool time_finish_requested=false;
    uint64_t time_revision=0;
    time_auto_t auto_time={0};
    unsigned loop_count=0;
    uint32_t app_swap_max_us=0;
    uint64_t network_result_id=0;
    uint32_t preferences_changed_at=0;
    radio_preferences_t pending_preferences=committed_preferences;
    preferences_writer_t preferences_writer;
    preferences_writer_init(&preferences_writer);
    bool preferences_saved_once=false;
    while(!stopping && !touch.failed && (probing || !keys.failed) && (persistent || tick()-start<seconds*1000)) {
        if(atomic_load(&backlight_failed)) { stopping=1; break; }
        uint32_t loop_start=tick();
        network_snapshot_t observed_network=network_runner_snapshot(&network_runner);
        if(!probing && tick()-time_refresh_at>=1000) {
            time_refresh_at=tick();
            int network_state=time_network_state();
            struct timespec monotonic; clock_gettime(CLOCK_MONOTONIC,&monotonic);
            bool uplink=controls.power==CONTROL_AWAKE && !observed_network.cellular.busy &&
                (observed_network.cellular.wifi_selected?
                 (observed_network.wifi.connected && !observed_network.wifi.busy):
                 observed_network.cellular.phase==CELL_ONLINE);
            if(time_auto_due(&auto_time,(uint64_t)monotonic.tv_sec*1000+monotonic.tv_nsec/1000000,uplink,network_state)) {
                bool started=time_started && time_runner_submit(&time_runner,APP_TIME_NETWORK,0)==APP_ACCEPTED;
                printf("UI_TIME_AUTO started=%u uplink=%s\n",started,observed_network.cellular.wifi_selected?"wifi":"lte");
                network_state=time_network_state();
            }
            if(network_state==2 && !time_finish_requested) {
                (void)time_auto_due(&auto_time,(uint64_t)monotonic.tv_sec*1000+monotonic.tv_nsec/1000000,uplink,2);
                time_finish_requested=time_started &&
                    time_runner_submit(&time_runner,APP_TIME_FINISH,0)==APP_ACCEPTED;
            }
            if(network_state!=2) time_finish_requested=false;
            if(network_state!=last_network_state && view.page==PAGE_DETAIL && (view.detail==1 || view.detail==5)) {
                if(time_started) (void)time_runner_submit(&time_runner,APP_TIME_READ,0);
            }
            last_network_state=network_state;
        }
        if(time_started && !probing) {
            time_runner_snapshot_t observed=time_runner_snapshot(&time_runner);
            if(observed.revision!=time_revision) {
                time_revision=observed.revision;
                view.time_status=observed.status;
                if(view.page==PAGE_DETAIL && (view.detail==1 || view.detail==5)) view.dirty=true;
            }
            bool busy=observed.operation.observed==APP_PENDING ||
                observed.operation.observed==APP_RUNNING;
            bool failed=observed.operation.observed==APP_FAILED ||
                observed.operation.observed==APP_UNCERTAIN;
            if(view.time_busy!=busy || view.time_failed!=failed) {
                view.time_busy=busy; view.time_failed=failed;
                if(view.page==PAGE_DETAIL && (view.detail==1 || view.detail==5)) view.dirty=true;
            }
        }
        lv_timer_handler();
        if(!probing) { linux_controls_poll(&keys); input_tick(&input,tick()); }
        struct timespec app_before,app_after;
        clock_gettime(CLOCK_MONOTONIC,&app_before);
        app_runtime_step(&application,tick());
        clock_gettime(CLOCK_MONOTONIC,&app_after);
        uint32_t app_us=(uint32_t)((app_after.tv_sec-app_before.tv_sec)*1000000L+
            (app_after.tv_nsec-app_before.tv_nsec)/1000L);
        if(app_us>app_swap_max_us) app_swap_max_us=app_us;
        if(fm_real) {
            if(player.lease_waiting && player.source==RADIO_SD) sd_gate_cancel(&sd_gate);
            sd_gate_poll(&sd_gate);
        }
        if(!probing && controls.power==CONTROL_STANDBY && display_policy.wake_pending &&
           !player.owned && (!scanning || !scan.running) &&
           player.status!=PLAYER_STOPPING && player.status!=PLAYER_FAULT) {
            controls_wake(&controls); view.page=PAGE_HOME; view.dirty=true;
            display_policy.wake_pending=false; display_policy.dimmed=false;
            display_policy.last_activity=tick();
            (void)backlight_request(&display_policy,view.brightness);
            printf("UI_WAKE home=1 autoplay=0 player=%u owned=%u\n",player.status,player.owned);
        }
        if(!probing && controls.power==CONTROL_AWAKE && !display_policy.dimmed &&
           !view.camera_request && !camera_client_busy(camera) && !microphone_view_blocks(&view) &&
           view.timeout_seconds && tick()-display_policy.last_activity>=view.timeout_seconds*1000U) {
            display_policy.dimmed=true; (void)backlight_request(&display_policy,0);
            printf("UI_DISPLAY_TIMEOUT player=%u owned=%u audio=unchanged\n",player.status,player.owned);
        }
        if(fm_real && !probing && view.page==PAGE_MUSIC && view.music_tab==RADIO_CD &&
           view.cd_status.state==CD_ABSENT && tick()-cd_refresh_at>=3000) {
            if(cd_audio_command(&cd_audio,CD_CMD_REFRESH)) cd_refresh_at=tick();
        }
        if(!probing && view.cellular_requested) {
            if(controls.power!=CONTROL_AWAKE) view.cellular_requested=false;
            else if(!player.owned && player.status!=PLAYER_STARTING && player.status!=PLAYER_STOPPING && player.status!=PLAYER_FAULT) {
                cellular_port_t cp=(cellular_port_t){&network_gate,network_gate_cell};
                if(!cp.request(cp.context,view.cellular_action,NULL)) {
                    snprintf(view.cellular_notice,sizeof(view.cellular_notice),"%s",observed_network.cellular.message);
                    fprintf(stderr,"UI_CELLULAR_REJECT action=%u reason=backend\n",(unsigned)view.cellular_action);
                }
                view.cellular_requested=false; view.dirty=true;
            }
        }
        network_gate_poll(&network_gate);
        observed_network=network_runner_snapshot(&network_runner);
        if(!probing && observed_network.id && observed_network.id!=network_result_id) {
            network_result_id=observed_network.id;
            if(!observed_network.last_accepted && observed_network.last_kind!=NETWORK_AUTOCONNECT) {
                char *notice=observed_network.last_kind==NETWORK_WIFI?
                    view.wifi_notice:view.cellular_notice;
                size_t cap=observed_network.last_kind==NETWORK_WIFI?
                    sizeof(view.wifi_notice):sizeof(view.cellular_notice);
                snprintf(notice,cap,"Servizio occupato o non disponibile. Riprova.");
                view.dirty=true;
            }
        }
        if(!probing && controls.power!=CONTROL_AWAKE && !player.owned &&
           (observed_network.cellular_running || observed_network.cellular_owned) &&
           observed_network.cellular.phase!=CELL_FAULT) {
            cellular_port_t cp=(cellular_port_t){&network_gate,network_gate_cell};
            (void)cp.request(cp.context,observed_network.cellular_running?CELL_CANCEL:CELL_DISABLE,NULL);
        }
        if(bluetooth_started && bluetooth_poll(&bluetooth) && !probing &&
           (view.page==PAGE_SETTINGS || (view.page==PAGE_DETAIL &&
            (view.detail==4 || view.detail==5)))) view.dirty=true;
        if(!probing) radio_view_network_state(&view,network_started?&observed_network.cellular:NULL,
                                               network_started?&observed_network.wifi:NULL,
                                               bluetooth_started?&bluetooth.state:NULL);
        char bt_address[18]="",preferred[18];
        bool locked=bt_output_preferred(preferred);
        if(bluetooth_started) for(unsigned i=0;i<bluetooth.state.count;++i) {
            const bt_device_t *d=&bluetooth.state.devices[i];
            if(d->connected && d->resolved && d->sink && d->pcm &&
               (!locked || !strcmp(preferred,d->address))) {
                snprintf(bt_address,sizeof(bt_address),"%s",d->address); break;
            }
        }
        bt_output_publish(bt_address);
        unsigned output_state=(unsigned)bt_output_state();
        if(!probing && view.output_state!=output_state) { view.output_state=output_state; view.dirty=true; }
        if(!probing && view.microphone) {
            microphone_archive_poll(&microphone_archive);
            mic_snapshot_t next=mic_snapshot(view.microphone);
            if(!view.microphone_request && !microphone_token)
                resources_cancel_pending(&resources,SERVICE_MICROPHONE,
                    resources.slots[SERVICE_MICROPHONE].generation);
            if(view.microphone_request && !microphone_token) {
                resource_grant_t intent=resources_request(&resources,SERVICE_MICROPHONE,
                    view.microphone_wait_at?view.microphone_wait_at:1,
                    RESOURCE_MICROPHONE|RESOURCE_AUDIO|RESOURCE_P4,true);
                if(intent.result==RESOURCE_GRANTED) microphone_token=intent.token;
            }
            if(microphone_token && !next.busy && next.safe && !view.microphone_request) {
                (void)resources_release_request(&resources,SERVICE_MICROPHONE,microphone_token);
                (void)resources_release_confirm(&resources,SERVICE_MICROPHONE,microphone_token);
                microphone_token=0;
            }
            if(next.revision!=view.microphone_status.revision) {
                if(next.count>view.microphone_status.count) view.microphone_selected=next.count-1;
                view.microphone_status=next; view.dirty=true;
            }
            mic_volume(view.microphone,controls.volume,controls.muted);
            if(view.page!=PAGE_MICROPHONE && (view.microphone_request || next.busy)) microphone_view_stop(&view);
            if(view.microphone_request) {
                if(tick()-view.microphone_wait_at>15000 || player.status==PLAYER_FAULT ||
                   (scanning && !scan.running && !atomic_load(&scan.released))) {
                    view.microphone_request=0; view.dirty=true;
                    snprintf(view.microphone_status.message,sizeof(view.microphone_status.message),"Audio non rilasciato: registrazione non avviata");
                } else if(!player.owned && !player.queued && player.status!=PLAYER_STOPPING &&
                          (!scanning || !scan.running) && !camera_client_busy(camera) &&
                          (!camera || camera->status.safe)) {
                    resource_grant_t grant=microphone_token?
                        (resource_grant_t){.result=RESOURCE_GRANTED,.token=microphone_token}:
                        resources_retry(&resources,SERVICE_MICROPHONE,
                            view.microphone_wait_at?view.microphone_wait_at:1);
                    if(grant.result==RESOURCE_GRANTED) {
                        bool new_lease=!microphone_token;
                        microphone_token=grant.token;
                        unsigned id=view.microphone_selected<next.count?next.records[view.microphone_selected].id:0;
                        bool started=mic_command(view.microphone,view.microphone_request==1?MIC_RECORD:MIC_PLAY,
                            view.microphone_source,view.microphone_boost,view.microphone_filter,id);
                        view.microphone_request=0; view.microphone_status=mic_snapshot(view.microphone); view.dirty=true;
                        if(!started && new_lease) {
                            (void)resources_release_request(&resources,SERVICE_MICROPHONE,microphone_token);
                            (void)resources_release_confirm(&resources,SERVICE_MICROPHONE,microphone_token);
                            microphone_token=0;
                        }
                        if(!started) {
                            snprintf(view.microphone_status.message,sizeof(view.microphone_status.message),"Microfono occupato o non disponibile");
                        }
                    }
                }
            }
            if(view.microphone_power_request && !view.microphone_status.busy && view.microphone_status.safe) {
                input_action_t pending=(input_action_t)(view.microphone_power_request-1);
                view.microphone_power_request=0; control_action(&display_policy,pending,0,tick());
            }
        }
        if(scanning) {
            if(station_cache_writer_poll(&cache_writer)) {
                confirmed_release(&resources,SERVICE_CACHE,&cache_token);
                view.fm_cache_error=!cache_writer.success;
                if(cache_writer.success) cache_generation=cache_writer.snapshot.generation;
                else cache_blocked=true; /* No repeated remounts after failure. */
                view.dirty=true;
            }
            bool browser_open=view.page==PAGE_BROWSER || view.browser.root || view.browser.observed.active;
            if(controls.power!=CONTROL_AWAKE || browser_open || view.camera_request || camera_client_busy(camera) ||
               microphone_view_blocks(&view) || player.lease_waiting) fm_scan_cancel(&scan);
            fm_scan_poll(&scan);
            if(scan_token && !scan.running) {
                (void)resources_release_request(&resources,SERVICE_SCAN,scan_token);
                if(atomic_load(&scan.released) && !scan.failed)
                    (void)resources_release_confirm(&resources,SERVICE_SCAN,scan_token);
                else (void)resources_uncertain(&resources,SERVICE_SCAN,scan_token);
                scan_token=0;
            }
            if(view.scan_requested) {
                fm_scan_cancel(&scan);
                if(!scan.running && !player.owned && !cache_writer.running && !cache_pending) {
                    fm_scan_reset(&scan);
                    scan_enabled=true; scan_recorded=false;
                    if(!have_cache) { displayed=0; catalog.sources[RADIO_FM].count=0; }
                    view.scan_requested=false; view.dirty=true;
                }
            }
            if(scan_enabled && controls.power==CONTROL_AWAKE && !view.scan_requested && !scan.running && !scan.complete && !scan.failed &&
               !browser_open && !view.camera_request && !camera_client_busy(camera) && !microphone_view_blocks(&view) &&
               !player.owned &&
               player.status!=PLAYER_STOPPING && player.status!=PLAYER_STARTING)
                {
                    resource_grant_t grant=resources_request(&resources,SERVICE_SCAN,++scan_generation,RESOURCE_TUNER,false);
                    if(grant.result==RESOURCE_GRANTED) {
                        scan_token=grant.token;
                        if(fm_scan_start(&scan)) scan_recorded=false;
                        else {
                            (void)resources_release_request(&resources,SERVICE_SCAN,scan_token);
                            (void)resources_release_confirm(&resources,SERVICE_SCAN,scan_token);
                            scan_token=0;
                        }
                    } else resources_cancel_pending(&resources,SERVICE_SCAN,scan_generation);
                }
            unsigned available=atomic_load(&scan.count);
            bool finished=!scan.running && atomic_load(&scan.done) && !scan_recorded;
            bool complete=finished && scan.complete && !scan.failed && atomic_load(&scan.released);
            if(complete) {
                displayed=0; catalog.sources[RADIO_FM].count=0;
                view.fm_cache_loaded=false; view.dirty=true;
                have_cache=true; /* Retain this complete catalog if a rescan fails. */
            }
            while((!have_cache || complete) && displayed<available) {
                unsigned khz=scan.frequencies[displayed];
                snprintf(fm_titles[displayed],sizeof(fm_titles[displayed]),"FM %u,%02u",
                         khz/1000,(khz%1000)/10);
                snprintf(fm_details[displayed],sizeof(fm_details[displayed]),"%u,%02u MHz",
                         khz/1000,(khz%1000)/10);
                fm_items[displayed]=(radio_item_t){fm_titles[displayed],fm_details[displayed],khz};
                catalog.sources[RADIO_FM].count=++displayed;
                view.dirty=true;
            }
            if(finished) {
                scan_recorded=true;
                if(complete && !cache_blocked && cache_generation<UINT64_MAX) {
                    memset(&fm_cache,0,sizeof(fm_cache)); fm_cache.kind=STATION_FM;
                    fm_cache.count=available; fm_cache.generation=cache_generation+1;
                    struct timespec mono; clock_gettime(CLOCK_MONOTONIC,&mono);
                    fm_cache.monotonic_seconds=(uint64_t)mono.tv_sec;
                    if(view.time_status.trusted && time(NULL)>0) fm_cache.utc_seconds=(uint64_t)time(NULL);
                    FILE *boot=fopen("/proc/sys/kernel/random/boot_id","r");
                    if(boot) {
                        if(!fgets(fm_cache.boot_id,sizeof(fm_cache.boot_id),boot)) fm_cache.boot_id[0]=0;
                        fclose(boot);
                    }
                    for(unsigned i=0;i<available;i++) fm_cache.entries[i].key=scan.frequencies[i];
                    cache_pending=true;
                    ++cache_request_id;
                }
            }
            if(cache_pending && !cache_writer.running) {
                resource_grant_t grant=resources_request(&resources,SERVICE_CACHE,
                    cache_request_id,RESOURCE_P10,false);
                if(grant.result==RESOURCE_GRANTED) {
                    cache_token=grant.token;
                    cache_pending=false;
                    if(!station_cache_writer_start(&cache_writer,&fm_cache)) {
                        confirmed_release(&resources,SERVICE_CACHE,&cache_token);
                        cache_blocked=view.fm_cache_error=true; view.dirty=true;
                    }
                }
            }
            if(view.scan_running!=scan.running || view.scan_complete!=scan.complete ||
               view.scan_failed!=scan.failed) {
                view.scan_running=scan.running; view.scan_complete=scan.complete;
                view.scan_failed=scan.failed; view.dirty=true;
            }
        }
        if(!probing && camera) {
            if(camera_client_poll(camera) &&
               !radio_view_camera_state(&view,&camera->status,&camera->pixels,
                                        camera->preview_number)) stopping=1;
            archive_gate_poll(&archive_gate);
            if(!view.camera_request && !camera_token)
                resources_cancel_pending(&resources,SERVICE_CAMERA,
                    resources.slots[SERVICE_CAMERA].generation);
            if(view.camera_request && !camera_token) {
                resource_grant_t intent=resources_request(&resources,SERVICE_CAMERA,
                    view.camera_wait_at?view.camera_wait_at:1,RESOURCE_CAMERA|RESOURCE_P4,true);
                if(intent.result==RESOURCE_GRANTED) camera_token=intent.token;
            }
            if(camera_token && !view.camera_request && camera->status.safe &&
               camera->status.state!=CAM_PREVIEW && !camera_client_busy(camera)) {
                (void)resources_release_request(&resources,SERVICE_CAMERA,camera_token);
                (void)resources_release_confirm(&resources,SERVICE_CAMERA,camera_token);
                camera_token=0;
            }
            if(camera->status.completed>view.camera_last_completed) {
                view.camera_last_completed=camera->status.completed;
                view.camera_flash_until=tick()+130;
                view.camera_photo_until=tick()+950;
                view.dirty=true;
            }
            if(view.page!=PAGE_CAMERA && view.camera_request==CAM_PREVIEW_START)
                view.camera_request=0;
            if(view.page!=PAGE_CAMERA) {
                if(camera->status.state==CAM_CAPTURE)
                    (void)camera_client_command(camera,CAM_CANCEL,0);
                else if(camera->status.state==CAM_PREVIEW)
                    (void)camera_client_command(camera,CAM_PREVIEW_STOP,0);
            }
            if(view.page==PAGE_CAMERA && !view.camera_request && !view.camera_power_request && !microphone_view_blocks(&view) &&
               (camera->status.state==CAM_OFF || camera->status.state==CAM_READY) &&
               !camera_client_busy(camera)) {
                view.camera_request=CAM_PREVIEW_START; view.camera_wait_at=tick();
                player_stop(&player,tick()); view.dirty=true;
            }
            if(view.camera_request) {
                if(tick()-view.camera_wait_at>15000 || player.status==PLAYER_FAULT ||
                   (scanning && !scan.running && !atomic_load(&scan.released))) {
                    view.camera_request=0; view.dirty=true;
                    snprintf(view.camera_status.message,sizeof(view.camera_status.message),"Audio non rilasciato: camera non avviata");
                } else if(!player.owned && !player.queued && player.status!=PLAYER_STOPPING &&
                          (!scanning || !scan.running)) {
                    resource_grant_t grant=camera_token?
                        (resource_grant_t){.result=RESOURCE_GRANTED,.token=camera_token}:
                        resources_retry(&resources,SERVICE_CAMERA,
                            view.camera_wait_at?view.camera_wait_at:1);
                    if(grant.result==RESOURCE_GRANTED && camera_client_command(camera,view.camera_request,0)) {
                        camera_token=grant.token;
                        camera->status.state=view.camera_request==CAM_PREVIEW_START?CAM_PREVIEW:CAM_CAPTURE;
                        view.camera_status.state=camera->status.state;
                        view.camera_request=0; view.dirty=true;
                    } else if(grant.result==RESOURCE_GRANTED && !camera_token) {
                        (void)resources_release_request(&resources,SERVICE_CAMERA,grant.token);
                        (void)resources_release_confirm(&resources,SERVICE_CAMERA,grant.token);
                    }
                }
            }
            if(view.camera_power_request && !camera_client_busy(camera) && camera->status.safe &&
               (camera->status.state==CAM_FINISHED || camera->status.state==CAM_BLOCKED ||
                camera->status.state==CAM_READY || camera->status.state==CAM_OFF)) {
                input_action_t pending=(input_action_t)(view.camera_power_request-1);
                view.camera_power_request=0; control_action(&display_policy,pending,0,tick());
            }
        }
        if(fm_real && (!async_audio_controls(&audio_executor,controls.volume,controls.muted) ||
                       async_audio_controls_failed(&audio_executor)))
            player_stop(&player,tick());
        if(fm_real) browser_audio_controls(&browser_audio,controls.volume,controls.muted,view.browser.output);
        if(fm_real) web_audio_controls(&web_audio,controls.volume,controls.muted);
        if(fm_real) cd_audio_controls(&cd_audio,controls.volume,controls.muted);
        if(fm_real) sd_audio_controls(&sd_audio,controls.volume,controls.muted);
        if(persistent && !probing) {
            if(preferences_writer_poll(&preferences_writer)) {
                confirmed_release(&resources,SERVICE_PREFERENCES,&preferences_token);
                if(preferences_writer.success) {
                    committed_preferences=preferences_writer.snapshot;
                    preferences_saved_once=true;
                }
            }
            radio_preferences_t current={.volume=controls.volume,.brightness=view.brightness,
                .timeout_seconds=view.timeout_seconds,.timezone=view.timezone,
                .last_fm_khz=view.fm_draft,
                .page=view.page>=PAGE_CAMERA?PAGE_SETTINGS:view.page==PAGE_HOME && view.resume_available?view.resume_page:view.page,
                .radio_tab=view.radio_tab,
                .music_tab=view.music_tab,.focus_fm=view.focus[RADIO_FM]};
            if(memcmp(&current,&committed_preferences,sizeof(current))) {
                if(memcmp(&current,&pending_preferences,sizeof(current))) {
                    pending_preferences=current; preferences_changed_at=tick();
                }
                if(tick()-preferences_changed_at>=2000 && !preferences_writer.running &&
                   !preferences_writer.blocked && !cache_pending) {
                    resource_grant_t grant=resources_request(&resources,SERVICE_PREFERENCES,
                        preferences_changed_at?preferences_changed_at:1,RESOURCE_P10,true);
                    if(grant.result==RESOURCE_GRANTED) {
                        preferences_token=grant.token;
                        if(!preferences_writer_start(&preferences_writer,&current))
                            confirmed_release(&resources,SERVICE_PREFERENCES,&preferences_token);
                        preferences_changed_at=tick();
                    }
                }
            } else preferences_changed_at=0;
            ui_save_state_t save_state=preferences_writer.blocked?UI_SAVE_UNCONFIRMED:
                preferences_writer.running &&
                !memcmp(&current,&preferences_writer.snapshot,sizeof(current))?UI_SAVE_RUNNING:
                memcmp(&current,&committed_preferences,sizeof(current))?UI_SAVE_DIRTY:
                preferences_saved_once?UI_SAVE_CONFIRMED:UI_SAVE_UNCHANGED;
            if(view.save_state!=save_state) {
                view.save_state=save_state;
                if(view.page==PAGE_DETAIL && view.detail==0) view.dirty=true;
            }
        }
        if(!probing && view.fm_rds) {
            if(memcmp(view.fm_rds,&view.fm_rds_rendered,sizeof(view.fm_rds_rendered))) {
                view.fm_rds_rendered=*view.fm_rds; view.dirty=true;
            }
            if(view.reception && memcmp(view.reception,&view.reception_rendered,sizeof(view.reception_rendered))) {
                view.reception_rendered=*view.reception; view.dirty=true;
            }
        }
        if(!probing) {
            view.browser_resources_safe=!resources_active(&resources,SERVICE_SCAN) &&
                !resources_active(&resources,SERVICE_CAMERA) &&
                !resources_active(&resources,SERVICE_MICROPHONE) &&
                (!camera || camera->status.safe) &&
                (!view.microphone || view.microphone_status.safe);
            radio_view_refresh(&view);
        }
        if(!probing && controls.power==CONTROL_SHUTDOWN_PREVIEW &&
           tick()-shutdown_notice_at>=2000) {
            printf("UI_SHUTDOWN_DISPLAY message=Arresto_in_corso\n");
            stopping=1;
        }
        uint32_t elapsed=tick()-loop_start;
        if(elapsed>loop_max) loop_max=elapsed;
        ++loop_count;
        if(tick()-metrics_at>=10000) {
            printf("UI_LOOP_METRICS interval_ms=%u iterations=%u work_max_ms=%u touch_reports=%u player=%u\n",
                tick()-metrics_at,loop_count,loop_max,touch.reports,player.status);
            app_snapshot_t brightness_metrics=brightness_started?
                app_runner_snapshot(&brightness_runner):(app_snapshot_t){0};
            app_snapshot_t time_metrics=time_started?
                time_runner_snapshot(&time_runner).operation:(app_snapshot_t){0};
            printf("UI_APP_METRICS step_max_us=%u brightness_queue_max=%u/%u time_queue_max=%u/%u audio_buffers_bytes=%zu\n",
                app_swap_max_us,brightness_metrics.command_high_water,brightness_metrics.event_high_water,
                time_metrics.command_high_water,time_metrics.event_high_water,
                sizeof(audio_executor.commands)+sizeof(audio_executor.results));
            metrics_at=tick(); loop_max=0; loop_count=0;
            app_swap_max_us=0;
        }
        const struct timespec delay={0,5000000};
        nanosleep(&delay,NULL);
    }
    player_stop(&player,tick());
    bool browser_failed=false;
    if(!probing) {
        browser_view_stop(&view.browser,tick());
        uint32_t browser_stop_at=tick();
        while(view.browser.observed.active && tick()-browser_stop_at<8000) {
            browser_view_poll(&view.browser,tick(),false);
            const struct timespec pause={0,5000000}; nanosleep(&pause,NULL);
        }
        browser_failed=!browser_view_cleanup(&view.browser);
        if(view.page==PAGE_BROWSER) view.page=PAGE_SETTINGS;
        printf("UI_BROWSER_CLEANUP confirmed=%u\n",!browser_failed);
    }
    bool camera_failed=false;
    bool camera_final=!getenv("RADIO_CAMERA_C2") || controls.power==CONTROL_SHUTDOWN_PREVIEW;
    if(!probing) mic_cancel(view.microphone);
    if(!probing && camera && (camera_final || camera_client_busy(camera)))
        camera_client_command(camera,camera_final?CAM_FINISH:CAM_CANCEL,0);
    if(brightness_started) {
        (void)app_runner_close(&brightness_runner);
        display_policy.brightness_runner=NULL;
    }
    if(time_started) {
        (void)time_runner_close(&time_runner);
        view.time_context=NULL;
    }
    if(!probing) (void)backlight_set(&display_policy,0);
    bt_output_publish(NULL);
    if(scanning) fm_scan_cancel(&scan);
    bool bluetooth_failed=bluetooth_started && !bluetooth_close(&bluetooth);
    printf("UI_BLUETOOTH_CLEANUP confirmed=%u services=external bonds=preserved\n",!bluetooth_failed);
    bool controls_failed=!probing && keys.failed;
    if(!probing) linux_controls_close(&keys);
    lv_indev_enable(touch.input,false);
    uint32_t cleanup_started=tick();
    while(player.status==PLAYER_STOPPING && tick()-cleanup_started<15000) {
        player_poll(&player,tick());
        if(!probing) radio_view_refresh(&view);
        lv_timer_handler();
        const struct timespec delay={0,5000000};
        nanosleep(&delay,NULL);
    }
    if(scanning) {
        cleanup_started=tick();
        while(scan.running && tick()-cleanup_started<15000) {
            fm_scan_poll(&scan);
            const struct timespec pause={0,10000000}; nanosleep(&pause,NULL);
        }
        if(scan_token) {
            (void)resources_release_request(&resources,SERVICE_SCAN,scan_token);
            if(!scan.running && atomic_load(&scan.released) && !scan.failed)
                (void)resources_release_confirm(&resources,SERVICE_SCAN,scan_token);
            else (void)resources_uncertain(&resources,SERVICE_SCAN,scan_token);
            scan_token=0;
        }
    }
    bool microphone_safe=mic_close(view.microphone); view.microphone=NULL;
    if(microphone_archive.pending)
        resources_cancel_pending(&resources,SERVICE_MIC_ARCHIVE,microphone_archive.generation);
    if(microphone_archive.token) {
        (void)resources_release_request(&resources,SERVICE_MIC_ARCHIVE,microphone_archive.token);
        if(microphone_safe) (void)resources_release_confirm(&resources,SERVICE_MIC_ARCHIVE,microphone_archive.token);
        else (void)resources_uncertain(&resources,SERVICE_MIC_ARCHIVE,microphone_archive.token);
    }
    if(microphone_token) {
        (void)resources_release_request(&resources,SERVICE_MICROPHONE,microphone_token);
        if(microphone_safe) (void)resources_release_confirm(&resources,SERVICE_MICROPHONE,microphone_token);
        else (void)resources_uncertain(&resources,SERVICE_MICROPHONE,microphone_token);
        microphone_token=0;
    }
    printf("UI_MICROPHONE_CLEANUP confirmed=%u\n",microphone_safe);
    bool audio_failed=browser_failed || !microphone_safe || player.owned || player.status==PLAYER_STOPPING ||
                      player.status==PLAYER_FAULT ||
                      (scanning && (scan.running || !atomic_load(&scan.released)));
    if(!async_audio_close(&audio_executor)) audio_failed=true;
    if(fm_real && !sd_audio_close(&sd_audio)) audio_failed=true;
    if(fm_real) {
        sd_gate_cancel(&sd_gate);
        if(!sd_catalog_close(&sd_catalog)) audio_failed=true;
        if(sd_gate.token) {
            (void)resources_release_request(&resources,SERVICE_SD,sd_gate.token);
            if(sd_catalog.safe) (void)resources_release_confirm(&resources,SERVICE_SD,sd_gate.token);
            else (void)resources_uncertain(&resources,SERVICE_SD,sd_gate.token);
        }
    }
    if(fm_real && !cd_audio_close(&cd_audio)) audio_failed=true;
    /* Stop and reap Web/SD/CD before dismantling their network dependency. */
    if(network_started && !network_runner_close(&network_runner)) audio_failed=true;
    bool wifi_failed=!cellular_linux_close(&cellular);
    if(network_gate.token) {
        (void)resources_release_request(&resources,SERVICE_NETWORK,network_gate.token);
        if(!wifi_failed) (void)resources_release_confirm(&resources,SERVICE_NETWORK,network_gate.token);
        else (void)resources_uncertain(&resources,SERVICE_NETWORK,network_gate.token);
    }
    if(audio_failed && fm_real) (void)emergency_audio_safe();
    /* Keep polling audio deadlines before waiting for the independent camera. */
    if(!probing && camera) {
        camera_failed=!camera_client_quiesce(camera,camera_final);
        if(archive_gate.pending)
            resources_cancel_pending(&resources,SERVICE_GALLERY,archive_gate.generation);
        if(archive_gate.token) {
            (void)resources_release_request(&resources,SERVICE_GALLERY,archive_gate.token);
            if(!camera_failed) (void)resources_release_confirm(&resources,SERVICE_GALLERY,archive_gate.token);
            else (void)resources_uncertain(&resources,SERVICE_GALLERY,archive_gate.token);
        }
        if(camera_token) {
            (void)resources_release_request(&resources,SERVICE_CAMERA,camera_token);
            if(!camera_failed) (void)resources_release_confirm(&resources,SERVICE_CAMERA,camera_token);
            else (void)resources_uncertain(&resources,SERVICE_CAMERA,camera_token);
            camera_token=0;
        }
        printf("UI_CAMERA_CLEANUP confirmed=%u final=%u\n",!camera_failed,camera_final);
    }
    station_cache_writer_close(&cache_writer);
    confirmed_release(&resources,SERVICE_CACHE,&cache_token);
    if(cache_pending) resources_cancel_pending(&resources,SERVICE_CACHE,cache_request_id);
    preferences_writer_close(&preferences_writer);
    confirmed_release(&resources,SERVICE_PREFERENCES,&preferences_token);
    if(preferences_writer.success) committed_preferences=preferences_writer.snapshot;
    resources_resume(&resources); /* Final storage commit after service quiescence. */
    if(persistent && !probing) {
        radio_preferences_t current={.volume=controls.volume,.brightness=view.brightness,
            .timeout_seconds=view.timeout_seconds,.timezone=view.timezone,
            .last_fm_khz=view.fm_draft,
            .page=view.page>=PAGE_CAMERA?PAGE_SETTINGS:view.page==PAGE_HOME && view.resume_available?view.resume_page:view.page,
            .radio_tab=view.radio_tab,
            .music_tab=view.music_tab,.focus_fm=view.focus[RADIO_FM]};
        if(memcmp(&current,&committed_preferences,sizeof(current))) {
            resource_grant_t grant=resources_request(&resources,SERVICE_PREFERENCES,
                tick()?tick():1,RESOURCE_P10,true);
            if(grant.result==RESOURCE_GRANTED) {
                preferences_token=grant.token;
                if(preferences_writer_start(&preferences_writer,&current)) {
                    preferences_writer_close(&preferences_writer);
                    printf("U27_PREFERENCES_FINAL committed=%u\n",preferences_writer.success);
                }
                confirmed_release(&resources,SERVICE_PREFERENCES,&preferences_token);
            }
        }
    }
    if(probing) touch_probe_destroy(&probe);
    else { radio_view_destroy(&view); camera_client_close(camera); }
    linux_touch_close(&touch);
    linux_display_close(&display);
    lv_deinit();
    web_catalog_close(&web);
    printf("UI_CLEANUP reports=%u presses=%u releases=%u resyncs=%u input_error=%u framebuffer=restored audio=%s\n",
           touch.reports,touch.presses,touch.releases,touch.resyncs,touch.failed,fm_real?"fm-real":"mock");
    printf("UI_CONTROLS_CLEANUP error=%u\n",controls_failed);
    printf("UI_AUDIO_CLEANUP release_confirmed=%u\n",!audio_failed);
    if(!probing && controls.power==CONTROL_SHUTDOWN_PREVIEW &&
       !(touch.failed || controls_failed || audio_failed || wifi_failed || bluetooth_failed || atomic_load(&backlight_failed) || camera_failed))
        printf("UI_SHUTDOWN_REQUEST cleanup=confirmed\n");
    return touch.failed || controls_failed || audio_failed || wifi_failed || bluetooth_failed || atomic_load(&backlight_failed) || camera_failed?1:0;
}
