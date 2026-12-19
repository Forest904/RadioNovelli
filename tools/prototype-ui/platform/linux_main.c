#define _POSIX_C_SOURCE 200809L
#include "browser/audio.h"
#include "platform/linux_display.h"
#include "platform/linux_touch.h"
#include "platform/linux_controls.h"
#include "services/mock_audio.h"
#include "services/mock_catalog.h"
#include "platform/linux_audio.h"
#include "platform/tuner_lease_trace.h"
#include "platform/dab_catalog.h"
#include "platform/web_audio.h"
#include "platform/cd_audio.h"
#include "platform/sd_audio.h"
#include "platform/local_video.h"
#include "services/web_decode.h"
#include "services/sd_decode.h"
#include "platform/fm_scan.h"
#include "platform/fm_catalog_runner.h"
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
#include "platform/connected_runner.h"
#include "platform/persistent_state.h"
#include "platform/station_cache.h"
#include "platform/preferences_writer.h"
#include "platform/eq_settings.h"
#include "platform/jack_input.h"
#include "platform/tuner_pcm.h"
#include "platform/preferences_runner.h"
#include "platform/personal_runner.h"
#include "platform/capture_runner.h"
#include "platform/shutdown_runner.h"
#include "platform/shutdown_worker.h"
#include "platform/bluetooth_runner.h"
#include "device_identity.h"
#include "platform/cellular_linux.h"
#include "core/resources.h"
#include "application/runtime.h"
#include "platform/app_runner.h"
#include "platform/async_audio.h"
#include <signal.h>
#include <stdatomic.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include "platform/backlight.h"
#include <fcntl.h>
#include <unistd.h>

static volatile sig_atomic_t stopping;
static atomic_bool backlight_failed;
static void stop_signal(int sig) { (void)sig; stopping=1; }
static const uint8_t *station_thumbnail(void *catalog,const char *id,const fm_rds_t *rds,
                                      size_t *bytes,unsigned *w,unsigned *h)
{
    const connected_thumbnail_t *art=id?connected_catalog_web_image(catalog,id):
        connected_catalog_fm(catalog,rds->name,rds->pi,rds->frequency,NULL);
    if(!art) return NULL;
    *bytes=art->bytes; *w=art->width; *h=art->height; return art->png;
}
typedef struct {
    radio_view_t *view;
    linux_touch_t *touch;
    backlight_t backlight;
    uint32_t last_activity;
    bool dimmed, wake_pending;
    app_runner_t *brightness_runner;
    mic_service_t *microphone;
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
static bool display_backlight_set(display_policy_t *d,unsigned percent)
{
    bool good=backlight_set(&d->backlight,percent);
    if(!good) { fprintf(stderr,"UI_BACKLIGHT_READBACK_FAILED\n"); atomic_store(&backlight_failed,true); }
    else printf("UI_BACKLIGHT requested=%u level=%u readback=%u physical_off_qualified=0\n",
                percent,d->backlight.requested,d->backlight.observed);
    return good;
}
static app_event_kind_t brightness_dispatch(void *context,const app_command_t *command,
                                            uint64_t *token)
{
    (void)token;
    if(command->kind==APP_SHUTDOWN || command->kind==APP_STOP)
        return APP_EVENT_RELEASED;
    if(command->kind!=APP_BRIGHTNESS) return APP_EVENT_FAILED;
    return display_backlight_set(context,(unsigned)command->value)?APP_EVENT_OBSERVED:APP_EVENT_FAILED;
}
static bool audio_controls_dispatch(void *context,unsigned volume,bool muted)
{ return linux_audio_controls(context,volume,muted); }
static bool backlight_request(display_policy_t *d,unsigned percent)
{
    if(!d->brightness_runner) return false;
    return app_runner_submit(d->brightness_runner,APP_BRIGHTNESS,(int32_t)percent,0,NULL)==APP_ACCEPTED;
}
static void display_change(void *context,unsigned brightness,unsigned timeout_seconds)
{
    display_policy_t *d=context;
    d->last_activity=tick();
    if(!d->dimmed && d->view->application->controls->power==CONTROL_AWAKE) (void)backlight_request(d,brightness);
    printf("UI_DISPLAY_SETTINGS brightness=%u timeout_s=%u volatile=1\n",brightness,timeout_seconds);
}
static void touch_activity(void *context)
{
    display_policy_t *d=context;
    d->last_activity=tick();
    if(d->view->application->controls->power==CONTROL_STANDBY) {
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
    if(action==INPUT_POWER_LONG) mic_observe_shutdown(d->microphone,false);
    /* Long press enters supervised shutdown with the worker still owned.
     * Short standby retains the existing deferred capture-stop behavior. */
    if(action==INPUT_POWER_SHORT && app_runtime_capture_blocks(v->application,SERVICE_MICROPHONE)) {
        app_runtime_capture_defer_power(v->application,SERVICE_MICROPHONE,action);
        app_runtime_microphone_cancel(v->application);
        return;
    }
    if((action==INPUT_POWER_SHORT || action==INPUT_POWER_LONG) &&
       (app_runtime_capture_transition(v->application,SERVICE_CAMERA).operation || (v->camera_available &&
        (v->camera_status.state==CAM_CAPTURE || v->camera_status.state==CAM_SAVE ||
         v->camera_status.state==CAM_PREVIEW)))) {
        app_runtime_capture_cancel(v->application,SERVICE_CAMERA);
        app_runtime_capture_defer_power(v->application,SERVICE_CAMERA,action);
        (void)app_runtime_camera(v->application,
            v->camera_status.state==CAM_PREVIEW?CAM_PREVIEW_STOP:CAM_CANCEL,0);
        return;
    }
    d->last_activity=now;
    if(v->application->controls->power==CONTROL_STANDBY) {
        if(action==INPUT_POWER_SHORT) { d->wake_pending=true; printf("UI_WAKE_REQUEST power=short\n"); return; }
        if(action!=INPUT_POWER_LONG) return;
    }
    if(v->application->controls->power==CONTROL_SHUTDOWN_PREVIEW) return;
    if(d->dimmed && action!=INPUT_POWER_SHORT && action!=INPUT_POWER_LONG) {
        d->dimmed=false; (void)backlight_request(d,v->brightness);
        /* The first mute click may silence ongoing playback during display
         * wake. Waking an already muted radio must never restore sound. */
        app_runtime_display_wake_control(v->application,action,now);
        printf("UI_DISPLAY_WAKE control=%u muted=%u\n",action,v->application->controls->muted);
        return;
    }
    radio_view_input(v,action,value,now);
    if(v->application->controls->power==CONTROL_SHUTDOWN_PREVIEW) {
        d->wake_pending=false;
        d->dimmed=false;
        (void)backlight_request(d,v->brightness);
        printf("UI_SHUTDOWN_PREPARE player=%u owned=%u queued=%u\n",v->application->player->status,v->application->player->owned,v->application->player->queued);
        mic_observe_shutdown(d->microphone,true);
        /* The application owns the notice deadline. Rendering remains in the
         * normal LVGL step while service cleanup keeps progressing. */
    }
    if(v->application->controls->power==CONTROL_STANDBY) {
        d->wake_pending=false;
        d->dimmed=false;
        d->touch->consume_until_release=true;
        (void)backlight_request(d,0);
        printf("UI_STANDBY player=%u owned=%u queued=%u\n",v->application->player->status,v->application->player->owned,v->application->player->queued);
    }
    const char *names[]={"navigate","volume","mute","power-short","power-long"};
    printf("UI_INPUT action=%s delta=%d volume=%u muted=%u power=%u page=%u focus_fm=%u focus_sd=%u\n",
           names[action],value,v->application->controls->volume,v->application->controls->muted,v->application->controls->power,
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
static bool cd_view_snapshot_try(void *context,cd_snapshot_t *snapshot)
{ return cd_audio_snapshot_try(context,snapshot); }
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
    if(!gate->token) {
        resource_grant_t grant=resources_request(gate->resources,SERVICE_SD,
            gate->generation,RESOURCE_SD,true);
        if(grant.result!=RESOURCE_GRANTED) return;
        gate->token=grant.token;
    }
    sd_snapshot_t state;
    if(!sd_catalog_snapshot_try(gate->catalog,&state)) return;
    gate->pending=false;
    gate->start_revision=state.revision;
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
        if(gate->token) {
            (void)resources_release_request(gate->resources,SERVICE_SD,gate->token);
            (void)resources_release_confirm(gate->resources,SERVICE_SD,gate->token);
            gate->token=0;
        } else resources_cancel_pending(gate->resources,SERVICE_SD,gate->generation);
        gate->pending=false;
        return;
    }
    if(gate->token) sd_catalog_cancel(gate->catalog);
}
static bool sd_gate_command(void *context,cd_command_t command)
{ return sd_view_command(((sd_gate_t *)context)->audio,command); }
static app_snapshot_t network_operation(void *context,uint32_t now_ms)
{
    (void)now_ms;
    return network_runner_snapshot(context).operation;
}
static void microphone_cancel_intent(void *context)
{ mic_cancel(context); }
static sd_play_snapshot_t sd_gate_snapshot(void *context)
{ return sd_view_snapshot(((sd_gate_t *)context)->audio); }
static bool sd_gate_snapshot_try(void *context,sd_play_snapshot_t *snapshot)
{ return sd_audio_snapshot_try(((sd_gate_t *)context)->audio,snapshot); }
static void sd_gate_poll(sd_gate_t *gate)
{
    if(gate->pending) {
        sd_gate_start(gate);
        if(gate->pending) return;
    }
    if(!gate->token) return;
    sd_snapshot_t state;
    if(!sd_catalog_snapshot_try(gate->catalog,&state)) return;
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
static bool runtime_time_submit(void *context,app_command_kind_t kind,unsigned value,
                                const char *text)
{
    time_runner_t *runner=context;
    return (kind==APP_TIME_SET?time_runner_set(runner,text):
        time_runner_submit(runner,kind,value))==APP_ACCEPTED;
}
static time_status_t runtime_time_snapshot(void *context)
{ return time_runner_snapshot(context).status; }

typedef struct {
    app_runtime_t *application;
    shutdown_runner_t *shutdown_runner;
    shutdown_worker_t browser_ui_worker,player_ui_worker;
    shutdown_worker_t services_worker,audio_worker,network_worker,camera_worker,storage_worker;
    bool network_safe,cellular_safe,sd_catalog_safe,time_safe;
    bool services_ui_done,audio_ui_done,player_unsafe,scanner_hardware_safe,microphone_safe;
    bool microphone_reaped,camera_hardware_safe;
    radio_view_t *view;
    controls_t *controls;
    player_t *player;
    resource_arbiter_t *resources;
    linux_touch_t *touch;
    linux_display_t *display;
    linux_controls_t *keys;
    touch_probe_t *probe;
    fm_catalog_runner_t *fm_runner;
    microphone_archive_runner_t *microphone_archive;
    camera_archive_runner_t *archive_gate;
    bluetooth_runner_t *bluetooth_runner;
    app_runner_t *brightness_runner;
    time_runner_t *time_runner;
    async_audio_t *audio_executor;
    sd_audio_t *sd_audio;
    sd_catalog_t *sd_catalog;
    sd_gate_t *sd_gate;
    cd_audio_t *cd_audio;
    network_runner_t *network_runner;
    connected_runner_t *connected;
    connected_catalog_t *connected_catalog;
    network_gate_t *network_gate;
    cellular_linux_t *cellular;
    preferences_runner_t *preferences_runner;
    personal_runner_t *personal_runner;
    web_catalog_t *web;
    mic_service_t *microphone;
    camera_client_t *camera;
    bool probing,fm_real,persistent,brightness_started,time_started,network_started;
    bool browser_failed,bluetooth_failed,controls_failed,audio_failed,wifi_failed;
    bool camera_failed,camera_final,storage_failed;
} linux_shutdown_state_t;

static bool linux_shutdown_phase(void *context,shutdown_phase_t phase)
{
    linux_shutdown_state_t *s=context;
#define application (*s->application)
#define view (*s->view)
#define controls (*s->controls)
#define player (*s->player)
#define resources (*s->resources)
#define shutdown_touch (*s->touch)
#define display (*s->display)
#define keys (*s->keys)
#define probe (*s->probe)
#define fm_runner (*s->fm_runner)
#define microphone_archive (*s->microphone_archive)
#define archive_gate (*s->archive_gate)
#define bluetooth_runner (*s->bluetooth_runner)
#define shutdown_brightness_runner (*s->brightness_runner)
#define time_runner (*s->time_runner)
#define audio_executor (*s->audio_executor)
#define sd_audio (*s->sd_audio)
#define sd_catalog (*s->sd_catalog)
#define sd_gate (*s->sd_gate)
#define cd_audio (*s->cd_audio)
#define network_runner (*s->network_runner)
#define network_gate (*s->network_gate)
#define cellular (*s->cellular)
#define preferences_runner (*s->preferences_runner)
#define web (*s->web)
#define microphone (s->microphone)
#define camera (s->camera)
#define probing (s->probing)
#define fm_real (s->fm_real)
#define persistent (s->persistent)
#define brightness_started (s->brightness_started)
#define time_started (s->time_started)
#define network_started (s->network_started)
#define browser_failed (s->browser_failed)
#define bluetooth_failed (s->bluetooth_failed)
#define controls_failed (s->controls_failed)
#define audio_failed (s->audio_failed)
#define wifi_failed (s->wifi_failed)
#define camera_failed (s->camera_failed)
#define camera_final (s->camera_final)
#define storage_failed (s->storage_failed)
    switch(phase) {
    case SHUTDOWN_SERVICES: {
        /* Polling and LVGL work are driven incrementally by linux_shutdown_poll. */
        return false;
    }
    case SHUTDOWN_AUDIO: {
        return false;
    }
    case SHUTDOWN_NETWORK: {
        /* The asynchronous adapter owns this phase in the Linux runner. */
        return false;
    }
    case SHUTDOWN_CAMERA: {
        return false;
    }
    case SHUTDOWN_STORAGE: {
    fm_catalog_runner_close_writer(&fm_runner,&application);
    preferences_runner_drain(&preferences_runner,&application);
    personal_runner_drain(s->personal_runner,&application);
    /* Only final transactions using the preferences lease may acquire p10 now. */
    if(persistent && !probing)
        preferences_runner_final(&preferences_runner,&application,
            app_runtime_preferences_snapshot(&application),tick());
    storage_failed=!app_runtime_storage_confirmed(&application,
        preferences_runner_blocked(&preferences_runner) || s->personal_runner->writer.blocked);
    printf("UI_STORAGE_CLEANUP confirmed=%u\n",!storage_failed);
        return !storage_failed;
    }
    case SHUTDOWN_DISPLAY: {

    bool view_safe=true,camera_client_safe=true;
    if(probing) touch_probe_destroy(&probe);
    else {
        view_safe=radio_view_destroy(&view);
        camera_client_safe=camera_client_close(camera);
    }
    bool touch_safe=linux_touch_close(&shutdown_touch);
    bool display_safe=linux_display_close(&display);
    lv_deinit();
    web_catalog_close(&web);
    connected_catalog_free(s->connected_catalog);
    printf("UI_CLEANUP reports=%u presses=%u releases=%u resyncs=%u input_error=%u framebuffer=%s audio=%s\n",
           shutdown_touch.reports,shutdown_touch.presses,shutdown_touch.releases,shutdown_touch.resyncs,shutdown_touch.failed,
           display_safe?"restore_attempted":"uncertain",fm_real?"fm-real":"mock");
    printf("UI_CONTROLS_CLEANUP error=%u\n",controls_failed);
    printf("UI_AUDIO_CLEANUP release_confirmed=%u\n",!audio_failed);
    app_cleanup_report_t report={
        !shutdown_touch.failed,!controls_failed,!audio_failed,!wifi_failed,
        !bluetooth_failed,!storage_failed,!atomic_load(&backlight_failed),!camera_failed
    };
    bool prior_confirmed=s->shutdown_runner!=NULL;
    if(s->shutdown_runner) for(unsigned phase=0;phase<SHUTDOWN_DISPLAY;++phase)
        if(!s->shutdown_runner->confirmed[phase]) prior_confirmed=false;
    bool shutdown_confirmed=prior_confirmed && view_safe && camera_client_safe &&
        touch_safe && display_safe && !probing &&
        app_runtime_shutdown_confirmed(&application,report);
    if(shutdown_confirmed)
        printf("UI_SHUTDOWN_REQUEST cleanup=confirmed\n");

    return view_safe && camera_client_safe && touch_safe && display_safe &&
            !shutdown_touch.failed &&
            (probing || controls.power!=CONTROL_SHUTDOWN_PREVIEW || shutdown_confirmed);
    }
    default: return false;
    }
}

#undef application
#undef view
#undef controls
#undef player
#undef resources
#undef shutdown_touch
#undef display
#undef keys
#undef probe
#undef fm_runner
#undef microphone_archive
#undef archive_gate
#undef bluetooth_runner
#undef shutdown_brightness_runner
#undef time_runner
#undef audio_executor
#undef sd_audio
#undef sd_catalog
#undef sd_gate
#undef cd_audio
#undef network_runner
#undef network_gate
#undef cellular
#undef preferences_runner
#undef web
#undef microphone
#undef camera
#undef probing
#undef fm_real
#undef persistent
#undef brightness_started
#undef time_started
#undef network_started
#undef browser_failed
#undef bluetooth_failed
#undef controls_failed
#undef audio_failed
#undef wifi_failed
#undef camera_failed
#undef camera_final
#undef storage_failed

static bool linux_shutdown_network_work(void *context)
{
    linux_shutdown_state_t *s=context;
    bool connected_safe=connected_runner_close(s->connected);
    s->network_safe=(!s->network_started || network_runner_close(s->network_runner)) && connected_safe;
    /* The runner may still dispatch through cellular after a failed reap. */
    s->cellular_safe=s->network_safe && cellular_linux_close(s->cellular);
    return s->network_safe && s->cellular_safe;
}

static bool linux_shutdown_services_work(void *context)
{
    linux_shutdown_state_t *s=context;
    if(!s->probing && !s->browser_failed) {
        app_runtime_browser_frame_retired(s->application);
        (void)app_runtime_browser_reset(s->application);
    }
    bool browser_reaped=s->probing || (!s->browser_failed &&
        app_runtime_browser_destroy(s->application));
    if(!browser_reaped) s->browser_failed=true;
    if(s->brightness_started && !app_runner_close(s->brightness_runner))
        atomic_store(&backlight_failed,true);
    s->time_safe=!s->time_started || time_runner_close(s->time_runner);
    if(!s->probing) (void)display_backlight_set(&display_policy,0);
    s->bluetooth_failed=!bluetooth_runner_close(s->bluetooth_runner);
    if(!s->probing && !linux_controls_close(s->keys)) s->controls_failed=true;
    return browser_reaped && s->time_safe && !s->bluetooth_failed &&
        !atomic_load(&backlight_failed);
}

static bool linux_shutdown_audio_work(void *context)
{
    linux_shutdown_state_t *s=context;
    s->scanner_hardware_safe=fm_catalog_runner_close_hardware(s->fm_runner);
    s->microphone_safe=mic_close_observed(s->microphone,&s->microphone_reaped);
    bool safe=!s->player_unsafe;
    if(!s->player_unsafe && !async_audio_close(s->audio_executor)) safe=false;
    if(s->fm_real && !s->player_unsafe) {
        if(!sd_audio_close(s->sd_audio)) safe=false;
        s->sd_catalog_safe=sd_catalog_close(s->sd_catalog);
        if(!s->sd_catalog_safe) safe=false;
        if(!cd_audio_close(s->cd_audio)) safe=false;
    }
    return safe && s->scanner_hardware_safe && s->microphone_safe;
}

static bool linux_shutdown_camera_work(void *context)
{
    linux_shutdown_state_t *s=context;
    s->camera_hardware_safe=s->probing || !s->camera ||
        camera_client_quiesce(s->camera,s->camera_final);
    return s->camera_hardware_safe;
}

static bool linux_shutdown_storage_work(void *context)
{ return linux_shutdown_phase(context,SHUTDOWN_STORAGE); }

/* These calls can enter an adapter syscall or wait on the Browser mutex.
 * Keep the contexts alive until their workers have actually been reaped. */
static bool linux_shutdown_browser_ui_work(void *context)
{
    linux_shutdown_state_t *s=context;
    if(s->probing) return true;
    app_runtime_browser_stop(s->application,tick());
    uint32_t began=tick();
    do {
        browser_snapshot_t snapshot=app_runtime_browser_snapshot(s->application,tick());
        if(!snapshot.active && !snapshot.operation.stopping) return true;
        const struct timespec pause={0,5000000}; nanosleep(&pause,NULL);
    } while(tick()-began<8000);
    return false;
}

static bool linux_shutdown_player_ui_work(void *context)
{
    linux_shutdown_state_t *s=context;
    uint32_t began=tick();
    while(s->player->status==PLAYER_STOPPING && tick()-began<15000) {
        player_poll(s->player,tick());
        if(s->player->status!=PLAYER_STOPPING) break;
        const struct timespec pause={0,5000000}; nanosleep(&pause,NULL);
    }
    return s->player->status!=PLAYER_STOPPING;
}

static shutdown_result_t linux_shutdown_poll(void *context,shutdown_phase_t phase,bool first)
{
    linux_shutdown_state_t *s=context;
    if(phase==SHUTDOWN_DISPLAY)
        return linux_shutdown_phase(context,phase)?SHUTDOWN_CONFIRMED:SHUTDOWN_UNCERTAIN;
    if(phase==SHUTDOWN_SERVICES) {
        if(first) {
            app_runtime_stop(s->application,tick());
            s->browser_failed=false;
            s->camera_failed=false;
            s->camera_final=!getenv("RADIO_CAMERA_C2") ||
                s->controls->power==CONTROL_SHUTDOWN_PREVIEW;
            if(!s->probing) {
                s->view->browser.close_requested=true;
                mic_cancel(s->microphone);
                if(s->camera && (s->camera_final || camera_client_busy(s->camera)))
                    camera_client_command(s->camera,
                        s->camera_final?CAM_FINISH:CAM_CANCEL,0);
            }
            lv_indev_enable(s->touch->input,false);
            if(!shutdown_worker_start(&s->browser_ui_worker,
                                      linux_shutdown_browser_ui_work,s))
                return SHUTDOWN_UNCERTAIN;
        }
        if(!s->services_ui_done) {
            bool browser_safe=false;
            if(!shutdown_worker_poll(&s->browser_ui_worker,&browser_safe))
                return SHUTDOWN_WAITING;
            if(!s->probing) {
                s->browser_failed=!browser_safe;
                if(browser_safe) browser_view_cleanup_local(&s->view->browser);
                if(s->view->page==PAGE_BROWSER) s->view->page=PAGE_SETTINGS;
                printf("UI_BROWSER_CLEANUP confirmed=%u\n",!s->browser_failed);
            }
            s->services_ui_done=true;
            if(!shutdown_worker_start(&s->services_worker,linux_shutdown_services_work,s))
                return SHUTDOWN_UNCERTAIN;
        }
        bool safe=false;
        if(!shutdown_worker_poll(&s->services_worker,&safe)) return SHUTDOWN_WAITING;
        if(s->brightness_started) display_policy.brightness_runner=NULL;
        if(s->time_started) app_runtime_bind_time(s->application,NULL,NULL,NULL);
        s->controls_failed|=!s->time_safe || (!s->probing && s->keys->failed);
        return safe && !s->browser_failed && !s->controls_failed?
            SHUTDOWN_CONFIRMED:SHUTDOWN_UNCERTAIN;
    }
    if(phase==SHUTDOWN_AUDIO) {
        if(first && !shutdown_worker_start(&s->player_ui_worker,
                                           linux_shutdown_player_ui_work,s))
            return SHUTDOWN_UNCERTAIN;
        if(!s->audio_ui_done) {
            bool player_safe=false;
            if(!shutdown_worker_poll(&s->player_ui_worker,&player_safe))
                return SHUTDOWN_WAITING;
            s->audio_ui_done=true;
            s->player_unsafe=!player_safe || s->player->owned ||
                s->player->status==PLAYER_STOPPING ||
                s->player->status==PLAYER_FAULT;
            s->audio_failed=s->browser_failed || s->player_unsafe;
            if(s->fm_real) sd_gate_cancel(s->sd_gate);
            if(!shutdown_worker_start(&s->audio_worker,linux_shutdown_audio_work,s))
                return SHUTDOWN_UNCERTAIN;
        }
        bool safe=false;
        if(!shutdown_worker_poll(&s->audio_worker,&safe)) return SHUTDOWN_WAITING;
        bool scanner_safe=fm_catalog_runner_close_observe(s->fm_runner,s->application,
                                                           s->scanner_hardware_safe);
        if(s->microphone_reaped) s->microphone=NULL;
        capture_runner_microphone_archive_close(s->microphone_archive,s->microphone_safe);
        app_runtime_capture_release(s->application,SERVICE_MICROPHONE,s->microphone_safe);
        printf("UI_MICROPHONE_CLEANUP confirmed=%u\n",s->microphone_safe);
        if(s->fm_real && s->sd_gate->token) {
            (void)resources_release_request(s->resources,SERVICE_SD,s->sd_gate->token);
            if(s->sd_catalog_safe && s->sd_catalog->safe)
                (void)resources_release_confirm(s->resources,SERVICE_SD,s->sd_gate->token);
            else (void)resources_uncertain(s->resources,SERVICE_SD,s->sd_gate->token);
        }
        s->audio_failed|=!safe || !scanner_safe;
        printf("UI_AUDIO_WORKER_CLEANUP confirmed=%u\n",!s->audio_failed);
        return s->audio_failed?SHUTDOWN_UNCERTAIN:SHUTDOWN_CONFIRMED;
    }
    if(phase==SHUTDOWN_CAMERA || phase==SHUTDOWN_STORAGE) {
        shutdown_worker_t *worker=phase==SHUTDOWN_CAMERA?&s->camera_worker:&s->storage_worker;
        shutdown_work_t work=phase==SHUTDOWN_CAMERA?
            linux_shutdown_camera_work:linux_shutdown_storage_work;
        if(first && !shutdown_worker_start(worker,work,s)) return SHUTDOWN_UNCERTAIN;
        bool safe=false;
        if(!shutdown_worker_poll(worker,&safe)) return SHUTDOWN_WAITING;
        if(phase==SHUTDOWN_CAMERA && !s->probing && s->camera) {
            s->camera_failed=!safe;
            capture_runner_camera_archive_close(s->archive_gate,safe);
            app_runtime_capture_release(s->application,SERVICE_CAMERA,safe);
            printf("UI_CAMERA_CLEANUP confirmed=%u final=%u\n",safe,s->camera_final);
        }
        return safe?SHUTDOWN_CONFIRMED:SHUTDOWN_UNCERTAIN;
    }
    if(phase!=SHUTDOWN_NETWORK) return SHUTDOWN_UNCERTAIN;
    if(first) {
        /* Stop and reap consumers before dismantling their network backend. */
        app_runtime_bind_external(s->application,APP_EXTERNAL_NETWORK,NULL,NULL);
        if(!shutdown_worker_start(&s->network_worker,linux_shutdown_network_work,s))
            return SHUTDOWN_UNCERTAIN;
    }
    bool safe=false;
    if(!shutdown_worker_poll(&s->network_worker,&safe)) return SHUTDOWN_WAITING;
    s->wifi_failed=!safe;
    if(!safe) s->audio_failed=true;
    if(s->network_gate->token) {
        (void)resources_release_request(s->resources,SERVICE_NETWORK,s->network_gate->token);
        if(safe)
            (void)resources_release_confirm(s->resources,SERVICE_NETWORK,s->network_gate->token);
        else (void)resources_uncertain(s->resources,SERVICE_NETWORK,s->network_gate->token);
    }
    if(s->audio_failed && s->fm_real) (void)emergency_audio_safe();
    printf("UI_NETWORK_CLEANUP confirmed=%u\n",safe);
    return !safe?SHUTDOWN_UNCERTAIN:
        s->audio_failed?SHUTDOWN_FAILED:SHUTDOWN_CONFIRMED;
}

static uint64_t linux_shutdown_clock(void *context)
{ (void)context; return tick(); }

int main(int argc, char **argv)
{
    extern int connected_browser_launch(bool youtube);
    if(argc==2 && !strcmp(argv[1],"--connected-browser")) return connected_browser_launch(false);
    if(argc==2 && !strcmp(argv[1],"--connected-youtube")) return connected_browser_launch(true);
    if(argc==3 && !strcmp(argv[1],"--install-release")) return connected_install_staged(argv[2]);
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
        printf("UI_TIME_STATUS os=%s rtc=%s source=%s validity=%s error=%s https_trusted=%u rtc_validity_known=%u rtc_invalid=%u rtc_voltage_flags=%u\n",
            status.os,status.rtc,status.source,status.validity,status.error,status.trusted,
            status.rtc_validity_known,status.rtc_data_invalid,status.rtc_voltage_flags);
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
            if(connect_result==125 || connect_result==124) return connect_result;
            char *info[]={"bluetoothctl","--timeout","3","info",argv[7],NULL};
            int info_result=bounded_command_expect(5,info,"Connected: yes");
            if(info_result==125 || info_result==124) return info_result;
            if(!info_result) return 0;
            return connect_result?connect_result:1;
        }
        return bounded_command((unsigned)seconds,&argv[3]);
    }
    if(argc==5 && !strcmp(argv[1],"--local-video")) {
        return local_video_exec(atoi(argv[2]),argv[3],atoi(argv[4]));
    }
    if(argc==4 && !strcmp(argv[1],"--sd-decode")) return sd_decode(atoi(argv[2]),strtoull(argv[3],NULL,10));
    if(argc==3 && !strcmp(argv[1],"--web-decode")) return web_decode(argv[2]);
    if(argc==3 && !strcmp(argv[1],"--web-trust-time")) return web_trust_time(argv[2]);
    if(argc==2 && strcmp(argv[1],"--version")==0) {
        puts(RADIO_CONNECTED_VERSION);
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
    radio_preferences_t preferences;
    radio_preferences_default(&preferences);
    bool preferences_loaded=persistent && radio_preferences_load("/persist/radio4g-data/v1",&preferences);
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
    if(!backlight_open(&display_policy.backlight,"/sys/class/backlight/*/brightness")) {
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
    static fm_catalog_runner_t fm_runner;
    linux_wifi_t wifi;
    linux_wifi_init(&wifi);
    cellular_linux_t cellular; cellular_linux_init(&cellular,&wifi);
    if(persistent && !probing) printf("U27_PREFERENCES loaded=%u\n",preferences_loaded);
    bluetooth_runner_t bluetooth_runner={0};
    bool bluetooth_started=bluetooth_runner_start(&bluetooth_runner);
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
    static station_cache_t dab_cache;
    station_cache_status_t dab_cache_status=persistent && fm_real && !probing?
        station_cache_load("/persist/radio4g-data/v1",STATION_DAB,&dab_cache):CACHE_MISSING;
    bool dab_loaded=(dab_cache_status==CACHE_VALID || dab_cache_status==CACHE_RECOVERED) &&
        dab_catalog_from_cache(&dab_catalog,&dab_cache);
    if(!dab_loaded) dab_loaded=fm_real && !probing && dab_catalog_load(&dab_catalog,dab_path);
    if(dab_loaded) catalog.sources[RADIO_DAB]=(radio_collection_t){dab_catalog.items,dab_catalog.count};
    else catalog.sources[RADIO_DAB]=(radio_collection_t){NULL,0};
    printf("DAB_CATALOG loaded=%u count=%u cache_status=%u reception_verified=0\n",
           dab_loaded,dab_loaded?dab_catalog.count:0,dab_cache_status);
    web_catalog_t web;
    web_catalog_open(&web,getenv("RADIO_WEB_CATALOG"));
    printf("WEB_CATALOG status=%u count=%u roma=%u skipped=%u device_verified=0\n",
        web.status,web.count,web.roma_count,web.skipped);
    bool scanning=persistent && fm_real && !probing;
    fm_catalog_runner_init(&fm_runner,scanning,&catalog);
    uint64_t dab_published_revision=0;
    uint64_t dab_favorite_generation=UINT64_MAX;
    uint8_t dab_favorite_keys[DAB_SERVICES_MAX][DAB_FINGERPRINT_SIZE]={0};
    audio_port_t port=fm_real?linux_audio_port(&real_audio):mock_audio_port(&mock);
    tuner_pcm_t tuner_pcm={0};
    if(fm_real) tuner_pcm_bind(&tuner_pcm,&real_audio.fm);
    /* The persistent TSV carries no unit/DB fingerprint. A matching total
     * cannot prove which service owns an index. Keep it browsable, but never
     * play a possibly different service under an inherited name. RAM lab
     * catalogs are produced by the explicit same-session diagnostic workflow. */
    if(fm_real) linux_audio_set_dab_count(&real_audio,dab_loaded && !persistent?dab_catalog.count:0);
    if(persistent && dab_loaded) fprintf(stderr,"DAB_CATALOG_PLAY_BLOCKED reason=db_identity_unverified\n");
    if(fm_real) port=web_audio_port(&web_audio,port,&web,NULL);
    if(fm_real) port=cd_audio_port(&cd_audio,port,NULL);
    if(fm_real) {
        if(!sd_catalog_init(&sd_catalog)) {
            fprintf(stderr,"SD_INIT_FAILED\n");
            if(bluetooth_started) bluetooth_runner_close(&bluetooth_runner);
            return 1;
        }
        port=sd_audio_port(&sd_audio,port,&sd_catalog,NULL);
        sd_audio.disc_generation=&cd_audio.disc_generation;
    }
    browser_audio_t browser_audio;
    if(fm_real) port=browser_audio_port(&browser_audio,port);
    resource_arbiter_t resources;
    resources_init(&resources);
    tuner_lease_trace_t tuner_trace;
    tuner_lease_trace_bind(&tuner_trace,&resources);
    async_audio_t audio_executor;
    fm_rds_t fm_rds={0};
    radio_reception_t reception={0};
    if(!async_audio_start(&audio_executor,port)) {
        fprintf(stderr,"AUDIO_EXECUTOR_START_FAILED\n");
        return 1;
    }
    player_init(&player,async_audio_port(&audio_executor));
    if(fm_real) async_audio_bind_controls(&audio_executor,audio_controls_dispatch,&real_audio);
    player_bind_resources(&player,&resources);
    network_runner_t network_runner={0};
    bool network_started=network_runner_start(&network_runner,&cellular,&wifi);
    network_gate_t network_gate={.resources=&resources,.runner=network_started?&network_runner:NULL};
    sd_gate_t sd_gate={.resources=&resources,.catalog=&sd_catalog,.audio=&sd_audio};
    camera_archive_runner_t archive_gate={.resources=&resources};
    camera_client_t *camera=NULL;
    microphone_archive_runner_t microphone_archive={.resources=&resources};
    controls_init(&controls);
    app_runtime_t application;
    app_runtime_init(&application,&player,&controls,&resources);
    (void)app_runtime_scan_observe(&application,false,false,false,
        fm_runner.cache_loaded_display,fm_runner.cache_error_display);
    if(network_started) app_runtime_bind_external(&application,APP_EXTERNAL_NETWORK,
        &network_runner,network_operation);
    archive_gate.application=&application;
    mic_service_t *microphone=NULL;
    if(fm_real) { controls.volume=preferences.volume; (void)async_audio_controls(&audio_executor,controls.volume,false); }
    if(probing) touch_probe_init(&probe,probe_report);
    else {
        radio_view_init(&view,&application,&catalog); view.app_version=RADIO_CONNECTED_VERSION; view.fm_real=fm_real; view.browser_audio_enabled=fm_real; view.dirty=true;
        view.dab_legacy_unverified=persistent;
        if(!getenv("RADIO_CAMERA_UNAVAILABLE")) camera=camera_client_start();
        archive_gate.camera=camera;
        app_runtime_bind_camera(&application,&archive_gate,capture_runner_camera_intent);
        if(camera && !radio_view_camera_state(&view,&camera->status,&camera->pixels,
                                              camera->preview_number)) stopping=1;
        if(fm_real) microphone=mic_start(persistent);
        display_policy.microphone=microphone;
        view.microphone_available=microphone!=NULL;
        microphone_archive.microphone=microphone;
        app_runtime_bind_microphone(&application,&microphone_archive,
            capture_runner_microphone_refresh,microphone,microphone_cancel_intent);
        if(fm_real) {
            async_audio_bind_tuner(&audio_executor,&real_audio.fm.rds,&real_audio.fm.reception);
            view.fm_rds=&fm_rds;
            view.reception=&reception;
        }
        preferences.eq.route=preferences.eq.route==3?3:0;
        app_runtime_preferences_restore(&application,preferences);
        view.eq=preferences.eq;
        view.eq_profile=EQ_INTERNAL;
        application.ports.jack_change=output_manual_jack;
        application.ports.eq_change=eq_settings_publish;
        eq_settings_publish(view.eq);
        if(persistent) {
            view.brightness=preferences.brightness; view.timeout_seconds=preferences.timeout_seconds;
            view.timezone=preferences.timezone;
            if(preferences.last_fm_khz) view.fm_draft=preferences.last_fm_khz;
            if(preferences.radio_tab<=RADIO_WEB) view.radio_tab=preferences.radio_tab;
            if(preferences.music_tab==RADIO_CD || preferences.music_tab==RADIO_SD)
                view.music_tab=preferences.music_tab;
            view.focus[RADIO_FM]=preferences.focus_fm;
            view.page=PAGE_HOME; /* Restored focus never starts playback. */
            view.resume_page=(ui_page_t)preferences.page;
            view.resume_available=preferences_loaded && preferences.page>PAGE_HOME && preferences.page<=PAGE_DETAIL;
            if(network_started && network_gate_begin(&network_gate)) {
                (void)network_runner_autoconnect(&network_runner);
                network_gate_poll(&network_gate);
            }
        }
        application.ports.wifi=(wifi_port_t){&network_gate,network_gate_wifi};
        application.ports.cellular=(cellular_port_t){&network_gate,network_gate_cell};
        bluetooth_runner_bind(&bluetooth_runner,&application);
        network_snapshot_t initial_network=network_runner_snapshot(&network_runner);
        radio_view_network_state(&view,network_started?&initial_network.cellular:NULL,
                                 network_started?&initial_network.wifi:NULL,
                                 bluetooth_runner_state(&bluetooth_runner));
        time_status_read(&view.time_status);
        view.web=&web; application.ports.web=&web; application.ports.web_select=web_catalog_select; view.web_real=fm_real;
        if(fm_real) app_runtime_bind_cd(&application,(app_cd_port_t){&cd_audio,cd_view_command,
            cd_view_snapshot,cd_view_snapshot_try},true);
        if(fm_real) app_runtime_bind_sd(&application,(app_sd_port_t){&sd_gate,
            sd_gate_command,sd_gate_snapshot,sd_gate_scan,sd_gate_cancel,
            sd_gate_snapshot_try,&sd_catalog,sd_catalog_port_snapshot,sd_catalog_port_page});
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
        if(bluetooth_started) bluetooth_runner_close(&bluetooth_runner);
        radio_view_destroy(&view);
        web_catalog_close(&web);
        (void)async_audio_close(&audio_executor);
        linux_touch_close(&touch); linux_display_close(&display); lv_deinit(); return 1;
    }
    app_runner_t brightness_runner;
    connected_runner_t connected={0};
    connected_catalog_t *connected_catalog=NULL;
    uint32_t last_failed_request=0;
    uint32_t music_request_id=player.request;
    ui_page_t music_page=view.page;
    radio_source_t music_source=player.source;
    if(persistent && !probing) (void)connected_runner_start(&connected);
    if(connected.started) {
        application.ports.connected_context=&connected;
        application.ports.support_enable=connected_support_enable;
        application.ports.update_request=connected_update_request;
        if(fm_real) {
            application.ports.directory_play=web_audio_directory_station;
            application.ports.directory_audio=&web_audio;
        }
    }
    bool brightness_started=app_runner_start(&brightness_runner,brightness_dispatch,&display_policy);
    if(brightness_started) display_policy.brightness_runner=&brightness_runner;
    else { atomic_store(&backlight_failed,true); stopping=1; }
    time_runner_t time_runner;
    bool time_started=time_runner_start(&time_runner,&view.time_status);
    if(time_started) app_runtime_bind_time(&application,&time_runner,
        runtime_time_submit,runtime_time_snapshot);
    else stopping=1;
    printf("UI_READY U25 shutdown=ordered time_source=%s time_validity=%s sd=WAV_MP3_RO cd=CDDA web=FFmpeg_HTTPS_AAC_HLS wifi=1 slider-scan=4 duration=%lu probe=%u audio=%s autoplay=off\n",probing?"probe":view.time_status.source,probing?"probe":view.time_status.validity,seconds,probing,fm_real?"fm-web-cd-sd-real":"mock");
    if(!probing) { application.ports.display_change=display_change; application.ports.display_context=&display_policy;
        (void)backlight_request(&display_policy,view.brightness); }
    fm_catalog_runner_start(&fm_runner,&application);
    uint32_t start=tick(),metrics_at=start,loop_max=0;
    bool cd_page_visible=false; uint64_t cd_stop_generation=0;
    uint32_t time_refresh_at=0;
    int last_network_state=0;
    bool time_finish_requested=false;
    uint64_t time_revision=0;
    time_auto_t auto_time={0};
    unsigned loop_count=0;
    uint32_t app_swap_max_us=0;
    uint64_t network_result_id=0;
    preferences_runner_t preferences_runner;
    preferences_runner_init(&preferences_runner,preferences,preferences_loaded);
    static personal_runner_t personal_runner;
    application.personal_persistent=persistent && !probing;
    personal_runner_init(&personal_runner,&application.personal,application.personal_persistent);
    view.personal=app_runtime_personal_snapshot(&application);
    view.dab_favorite_keys=(const uint8_t (*)[DAB_FINGERPRINT_SIZE])dab_favorite_keys;
    jack_input_t jack;
    jack_input_open(&jack,fm_real && !probing);
    while(!stopping && !touch.failed && (probing || !keys.failed) && (persistent || tick()-start<seconds*1000)) {
        if(atomic_load(&backlight_failed)) { stopping=1; break; }
        uint32_t loop_start=tick();
        network_snapshot_t observed_network=network_runner_snapshot(&network_runner);
        if(music_request_id!=player.request || music_page!=view.page || music_source!=player.source) {
            connected_music_cancel(&connected);
            view.music_result[0]=view.music_query[0]=0;
            music_request_id=player.request; music_page=view.page; music_source=player.source;
        }
        if(!probing && tick()-time_refresh_at>=1000) {
            time_refresh_at=tick();
            int network_state=time_network_state();
            struct timespec monotonic; clock_gettime(CLOCK_MONOTONIC,&monotonic);
            bool uplink=controls.power==CONTROL_AWAKE && !observed_network.cellular.busy &&
                (observed_network.cellular.wifi_selected?
                 (observed_network.wifi.connected && !observed_network.wifi.busy):
                 observed_network.cellular.phase==CELL_ONLINE);
            connected_runner_network(&connected,uplink);
            char result[512]="",query[256]="";
            bool available=connected_music_snapshot(&connected,result,query);
            view.browser.connected_search=available;
            youtube_search_port_t youtube=connected_youtube_port(&connected);
            if(app_runtime_youtube_available(&application)!=(youtube.submit!=NULL)) view.dirty=true;
            app_runtime_bind_youtube(&application,youtube);
            view.browser.youtube_online=uplink;
            if(available!=!!application.ports.music_request || strcmp(view.music_result,result) || strcmp(view.music_query,query)) {
                application.ports.music_request=available?connected_music_request:NULL;
                strcpy(view.music_result,result); strcpy(view.music_query,query); view.dirty=true;
            }
            update_status_t update={0};
            connected_update_snapshot(&connected,&update);
            if(update.configured && !application.ports.directory_request) {
                application.ports.directory_request=connected_directory_request;
                view.dirty=true;
            }
            web_directory_page_t *directory_page=&view.directory_page;
            if(connected_directory_take(&connected,directory_page)) {
                lv_image_cache_drop(&view.station_image);
                view.directory_busy=false;
                view.directory_selected=0;
                for(unsigned i=0;i<directory_page->count;++i)
                    if(!strcmp(directory_page->query.logo_station,directory_page->stations[i].id)) {
                        view.directory_selected=i; break;
                    }
                view.dirty=true;
            }
            if(memcmp(&view.update,&update,sizeof(update))) {
                view.update=update;
                if(view.page==PAGE_DETAIL) view.dirty=true;
            }
            if(player.status==PLAYER_ERROR && player.request!=last_failed_request) {
                last_failed_request=player.request;
                connected_runner_error(&connected);
            }
            if(!player.owned && !player.queued && player.status==PLAYER_STOPPED) {
                connected_catalog_t *next=connected_runner_take(&connected);
                if(next) {
                    web_catalog_t *incoming=connected_catalog_web(next);
                    if(web.has_selection && web.selected<web.count) {
                        const char *selected_id=web.stations[web.selected].id;
                        for(unsigned i=0;i<incoming->count;++i)
                            if(!strcmp(selected_id,incoming->stations[i].id)) {
                                incoming->has_selection=true; incoming->selected=i; break;
                            }
                    }
                    web_catalog_close(&web);
                    web=*incoming; *incoming=(web_catalog_t){0};
                    lv_image_cache_drop(&view.station_image);
                    connected_catalog_free(connected_catalog);
                    connected_catalog=next;
                    application.ports.station_art=station_thumbnail; application.ports.art_context=next;
                    view.web_page[0]=view.web_page[1]=0;
                    view.web_scroll[0]=view.web_scroll[1]=0; view.dirty=true;
                }
            }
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
        if(!probing) radio_view_publish_navigation(&view);
        app_runtime_step(&application,tick());
        clock_gettime(CLOCK_MONOTONIC,&app_after);
        uint32_t app_us=(uint32_t)((app_after.tv_sec-app_before.tv_sec)*1000000L+
            (app_after.tv_nsec-app_before.tv_nsec)/1000L);
        if(app_us>app_swap_max_us) app_swap_max_us=app_us;
        if(fm_real) {
            if(player.lease_waiting && player.source==RADIO_SD) sd_gate_cancel(&sd_gate);
            sd_gate_poll(&sd_gate);
        }
        if(!probing && app_runtime_wake_if_ready(&application,
           display_policy.wake_pending,fm_catalog_runner_running(&fm_runner))) {
            view.page=PAGE_HOME; view.dirty=true;
            display_policy.wake_pending=false; display_policy.dimmed=false;
            display_policy.last_activity=tick();
            (void)backlight_request(&display_policy,view.brightness);
            printf("UI_WAKE home=1 autoplay=0 player=%u owned=%u\n",player.status,player.owned);
        }
        if(!probing && !view.sd_play.video && app_runtime_display_should_dim(&application,display_policy.dimmed,
           app_runtime_capture_transition(&application,SERVICE_CAMERA).operation!=0,camera_client_busy(camera),app_runtime_capture_blocks(&application,SERVICE_MICROPHONE),
           view.timeout_seconds,tick(),display_policy.last_activity)) {
            display_policy.dimmed=true; (void)backlight_request(&display_policy,0);
            printf("UI_DISPLAY_TIMEOUT player=%u owned=%u audio=unchanged\n",player.status,player.owned);
        }
        bool cd_visible=controls.power==CONTROL_AWAKE && view.page==PAGE_MUSIC && view.music_tab==RADIO_CD;
        if(fm_real && ((cd_page_visible && !cd_visible) || cd_stop_generation!=application.stop_generation)) {
            atomic_fetch_add(&cd_audio.probe_generation,1);
            if(view.sd_play.video && cd_page_visible && !cd_visible && player.source==RADIO_CD)
                app_runtime_stop(&application,tick());
        }
        cd_page_visible=cd_visible; cd_stop_generation=application.stop_generation;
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
        if(!probing && app_network_stop_needed(controls.power==CONTROL_AWAKE,
           player.owned,observed_network.cellular_running,
           observed_network.cellular_owned,observed_network.cellular.phase==CELL_FAULT)) {
            cellular_port_t cp=(cellular_port_t){&network_gate,network_gate_cell};
            (void)app_runtime_cellular(&application,cp,
                observed_network.cellular_running?CELL_CANCEL:CELL_DISABLE,NULL);
        }
        if(bluetooth_runner_step(&bluetooth_runner) && !probing &&
           (view.page==PAGE_SETTINGS || (view.page==PAGE_DETAIL &&
            (view.detail==4 || view.detail==5)))) view.dirty=true;
        if(!probing) radio_view_network_state(&view,network_started?&observed_network.cellular:NULL,
                                               network_started?&observed_network.wifi:NULL,
                                               bluetooth_runner_state(&bluetooth_runner));
        bool tuner_digital=tuner_pcm_active();
        if(!probing && view.tuner_pcm_active!=tuner_digital) {
            view.tuner_pcm_active=tuner_digital;
            view.dirty=true;
        }
        int jack_state=atomic_load(&jack.state);
        if(!probing && (view.sensed_jack!=(jack_state==1) || view.jack_detect!=(jack_state>=0))) {
            view.jack_detect=jack_state>=0;
            view.sensed_jack=jack_state==1;
            if(view.jack_detect) { view.manual_jack=false; output_manual_jack(false); }
            output_sensed_jack(view.sensed_jack);
            view.dirty=true;
        }
        char bt_address[18];
        bool ready=bt_output_target(bt_address);
        if(!probing && ready!=view.bt_ready) { view.bt_ready=ready; view.dirty=true; }
        unsigned output_state=(player.source==RADIO_FM || player.source==RADIO_DAB)?
            tuner_output_state():(unsigned)bt_output_state();
        if(!probing && view.output_state!=output_state) { view.output_state=output_state; view.dirty=true; }
        if(!probing && microphone) {
            mic_snapshot_t mic= capture_runner_microphone_step(&application,microphone,camera,
                fm_catalog_runner_running(&fm_runner),
                scanning && !fm_catalog_runner_released(&fm_runner),tick(),
                &display_policy,control_action,&microphone_archive,
                capture_runner_microphone_archive_poll);
            radio_view_microphone_state(&view,mic);
        }
        if(scanning) {
            bool browser_open=view.page==PAGE_BROWSER || view.browser.root || view.browser.observed.active;
            app_scan_inputs_t scan_inputs={
                .browser_open=browser_open,.camera_pending=app_runtime_capture_transition(&application,SERVICE_CAMERA).operation!=0,
                .camera_busy=camera_client_busy(camera),
                .microphone_busy=app_runtime_capture_blocks(&application,SERVICE_MICROPHONE),
                .player_lease_waiting=player.lease_waiting,.player_owned=player.owned,
                .player_transitioning=player.status==PLAYER_STOPPING ||
                    player.status==PLAYER_STARTING};
            if(fm_catalog_runner_step(&fm_runner,&application,scan_inputs,
                                      view.time_status.trusted)) view.dirty=true;
            if(dab_published_revision!=fm_runner.dab_revision &&
               !player.owned && !player.queued && !player.lease_waiting) {
                unsigned count=fm_runner.dab_verified?fm_runner.dab_cache.count:0;
                linux_audio_set_dab_catalog(&real_audio,count,
                    (const uint8_t (*)[DAB_INFO_SIZE])fm_runner.scan.dab_info,
                    (const char (*)[96])fm_runner.scan.names,
                    (const char (*)[64])fm_runner.scan.ensembles);
                dab_published_revision=fm_runner.dab_revision;
                ++application.dab_revision;
                view.focus[RADIO_DAB]=0;
                view.dirty=true;
            }
            if(dab_favorite_generation!=fm_runner.dab_cache.generation) {
                dab_favorite_generation=fm_runner.dab_cache.generation;
                view.dab_favorite_count=fm_runner.dab_cache.count;
                for(unsigned i=0;i<view.dab_favorite_count;++i)
                    memcpy(dab_favorite_keys[i],fm_runner.dab_cache.entries[i].service_hash,DAB_FINGERPRINT_SIZE);
                view.dirty=true;
            }
            bool dab_blocked=!application.dab_verified ||
                dab_published_revision!=fm_runner.dab_revision;
            if(view.dab_legacy_unverified!=dab_blocked) {
                view.dab_legacy_unverified=dab_blocked; view.dirty=true;
            }
        }
        if(!probing && camera) {
            if(capture_runner_camera_step(&application,camera,
                fm_catalog_runner_running(&fm_runner),
                scanning && !fm_catalog_runner_released(&fm_runner),tick(),
                &display_policy,control_action,&archive_gate,
                capture_runner_camera_archive_poll) &&
               !radio_view_camera_state(&view,&camera->status,&camera->pixels,camera->preview_number)) stopping=1;
        }
        if(fm_real && (!async_audio_controls(&audio_executor,controls.volume,controls.muted) ||
                       async_audio_controls_failed(&audio_executor)))
            app_runtime_stop(&application,tick());
        if(fm_real) browser_audio_controls(&browser_audio,controls.volume,controls.muted,view.browser.output);
        if(fm_real) web_audio_controls(&web_audio,controls.volume,controls.muted);
        if(fm_real) cd_audio_controls(&cd_audio,controls.volume,controls.muted);
        if(fm_real) sd_audio_controls(&sd_audio,controls.volume,controls.muted);
        if(persistent && !probing) {
            radio_preferences_t current=app_runtime_preferences_snapshot(&application);
            bool cache_pending=fm_catalog_runner_cache_pending(&fm_runner);
            ui_save_state_t save_state=preferences_runner_step(&preferences_runner,
                &application,current,cache_pending || application.personal.busy,tick());
            if(!preferences_runner.writer.running &&
               personal_runner_step(&personal_runner,&application))
                view.dirty=true;
            if(view.save_state!=save_state) {
                view.save_state=save_state;
                if(view.page==PAGE_DETAIL) view.dirty=true;
            }
        }
        if(!probing && view.fm_rds) {
            async_audio_tuner_snapshot(&audio_executor,&fm_rds,&reception);
            if(scanning && fm_catalog_runner_observe_rds(&fm_runner,view.fm_rds,
                                                          view.time_status.trusted))
                view.dirty=true;
            if(memcmp(view.fm_rds,&view.fm_rds_rendered,sizeof(view.fm_rds_rendered))) {
                view.fm_rds_rendered=*view.fm_rds; view.dirty=true;
            }
            if(view.reception && memcmp(view.reception,&view.reception_rendered,sizeof(view.reception_rendered))) {
                view.reception_rendered=*view.reception; view.dirty=true;
            }
        }
        if(!probing) {
            view.browser_resources_safe=app_browser_safe(
                resources_active(&resources,SERVICE_SCAN),
                resources_active(&resources,SERVICE_CAMERA),
                resources_active(&resources,SERVICE_MICROPHONE),
                !camera || camera->status.safe,
                !microphone || view.microphone_status.safe);
            app_runtime_browser_flow_step(&application,radio_view_browser_environment(&view),tick());
            radio_view_refresh(&view);
        }
        if(!probing && app_runtime_shutdown_notice_due(&application,tick())) {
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
    linux_shutdown_state_t shutdown_state={
        .application=&application,.view=&view,.controls=&controls,.player=&player,
        .resources=&resources,.touch=&touch,.display=&display,.keys=&keys,.probe=&probe,
        .fm_runner=&fm_runner,.microphone_archive=&microphone_archive,
        .archive_gate=&archive_gate,.bluetooth_runner=&bluetooth_runner,
        .brightness_runner=&brightness_runner,.time_runner=&time_runner,
        .audio_executor=&audio_executor,.sd_audio=&sd_audio,.sd_catalog=&sd_catalog,
        .sd_gate=&sd_gate,.cd_audio=&cd_audio,.network_runner=&network_runner,
        .network_gate=&network_gate,.cellular=&cellular,
        .connected=&connected,.connected_catalog=connected_catalog,
        .preferences_runner=&preferences_runner,.personal_runner=&personal_runner,.web=&web,
        .microphone=microphone,.camera=camera,.probing=probing,.fm_real=fm_real,
        .persistent=persistent,.brightness_started=brightness_started,
        .time_started=time_started,.network_started=network_started
    };
    shutdown_runner_t shutdown_runner={.context=&shutdown_state,.poll=linux_shutdown_poll,
                                       .clock_ms=linux_shutdown_clock};
    shutdown_state.shutdown_runner=&shutdown_runner;
    const uint32_t budgets[SHUTDOWN_PHASE_COUNT]={60000,65000,CELLULAR_SHUTDOWN_BUDGET_MS,60000,30000,0};
    uint64_t shutdown_began=tick();
    shutdown_runner_begin(&shutdown_runner,shutdown_began,budgets);
    uint64_t shutdown_report_at=shutdown_began;
    unsigned shutdown_reported=0;
    for(;;) {
        bool finished=shutdown_runner_poll(&shutdown_runner,tick());
        uint64_t now=tick();
        for(unsigned phase=0;phase<SHUTDOWN_PHASE_COUNT;++phase) {
            bool started=(shutdown_runner.started_mask&(1u<<phase))!=0;
            bool done=shutdown_runner.result[phase]!=SHUTDOWN_WAITING;
            if((done && !(shutdown_reported&(1u<<phase))) ||
               (started && !done && now-shutdown_report_at>=5000)) {
                fprintf(stderr,"UI_SHUTDOWN_PROGRESS phase=%u result=%u started=%u elapsed_ms=%llu\n",
                    phase,shutdown_runner.result[phase],started,
                    (unsigned long long)(started?now-shutdown_runner.started_at_ms[phase]:0));
                if(done) shutdown_reported|=1u<<phase;
            }
        }
        if(now-shutdown_report_at>=5000) shutdown_report_at=now;
        if(finished) break;
        const struct timespec pause={0,10000000};
        nanosleep(&pause,NULL);
    }
    if(shutdown_runner.result[SHUTDOWN_NETWORK]==SHUTDOWN_UNCERTAIN && network_gate.token) {
        (void)resources_release_request(&resources,SERVICE_NETWORK,network_gate.token);
        (void)resources_uncertain(&resources,SERVICE_NETWORK,network_gate.token);
    }
    bool shutdown_safe=shutdown_runner_confirmed(&shutdown_runner);
    for(unsigned phase=0;phase<SHUTDOWN_PHASE_COUNT;++phase) {
        bool started=(shutdown_runner.started_mask&(1u<<phase))!=0;
        uint64_t elapsed=started?
            shutdown_runner.finished_at_ms[phase]-shutdown_runner.started_at_ms[phase]:0;
        printf("UI_SHUTDOWN_PHASE phase=%u result=%u outcome=%u started=%u elapsed_ms=%llu\n",
            phase,shutdown_runner.result[phase],shutdown_runner.operation[phase].outcome,
            started,(unsigned long long)elapsed);
    }
    printf("UI_SHUTDOWN_TOTAL elapsed_ms=%llu confirmed=%u\n",
        (unsigned long long)(tick()-shutdown_began),shutdown_safe);
    if(!shutdown_safe) printf("UI_SHUTDOWN_REQUEST cleanup=uncertain\n");
    if(!shutdown_safe ||
       (shutdown_state.browser_ui_worker.started && !shutdown_state.browser_ui_worker.joined) ||
       (shutdown_state.player_ui_worker.started && !shutdown_state.player_ui_worker.joined) ||
       (shutdown_state.services_worker.started && !shutdown_state.services_worker.joined) ||
       (shutdown_state.audio_worker.started && !shutdown_state.audio_worker.joined) ||
       (shutdown_state.network_worker.started && !shutdown_state.network_worker.joined) ||
       (shutdown_state.camera_worker.started && !shutdown_state.camera_worker.joined) ||
       (shutdown_state.storage_worker.started && !shutdown_state.storage_worker.joined)) {
        /* Uncertain nested workers may still own stack-backed service contexts. */
        fflush(NULL);
        _Exit(1);
    }
    if(!jack_input_close(&jack)) _Exit(1);
    return shutdown_safe?0:1;
}
