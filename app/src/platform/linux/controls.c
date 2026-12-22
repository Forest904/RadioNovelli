#include "src/platform/linux/internal.h"

display_policy_t display_policy;
bool linux_emergency_audio_safe(void)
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
bool linux_display_backlight_set(display_policy_t *d,unsigned percent)
{
    bool good=backlight_set(&d->backlight,percent);
    if(!good) { fprintf(stderr,"UI_BACKLIGHT_READBACK_FAILED\n"); atomic_store(&backlight_failed,true); }
    else printf("UI_BACKLIGHT requested=%u level=%u readback=%u physical_off_qualified=0\n",
                percent,d->backlight.requested,d->backlight.observed);
    return good;
}
app_event_kind_t linux_brightness_dispatch(void *context,const app_command_t *command,
                                            uint64_t *token)
{
    (void)token;
    if(command->kind==APP_SHUTDOWN || command->kind==APP_STOP)
        return APP_EVENT_RELEASED;
    if(command->kind!=APP_BRIGHTNESS) return APP_EVENT_FAILED;
    return linux_display_backlight_set(context,(unsigned)command->value)?APP_EVENT_OBSERVED:APP_EVENT_FAILED;
}
bool linux_audio_controls_dispatch(void *context,unsigned volume,bool muted)
{ return linux_audio_controls(context,volume,muted); }
bool linux_backlight_request(display_policy_t *d,unsigned percent)
{
    if(!d->brightness_runner) return false;
    return app_runner_submit(d->brightness_runner,APP_BRIGHTNESS,(int32_t)percent,0,NULL)==APP_ACCEPTED;
}
void linux_display_change(void *context,unsigned brightness,unsigned timeout_seconds)
{
    display_policy_t *d=context;
    d->last_activity=linux_tick();
    if(!d->dimmed && d->view->application->controls->power==CONTROL_AWAKE) (void)linux_backlight_request(d,brightness);
    printf("UI_DISPLAY_SETTINGS brightness=%u timeout_s=%u volatile=1\n",brightness,timeout_seconds);
}
void linux_touch_activity(void *context)
{
    display_policy_t *d=context;
    d->last_activity=linux_tick();
    if(d->view->application->controls->power==CONTROL_STANDBY) {
        d->touch->consume_until_release=true;
        d->wake_pending=true;
        printf("UI_WAKE_REQUEST touch=consumed\n");
    } else if(d->dimmed) {
        d->touch->consume_until_release=true;
        d->dimmed=false;
        (void)linux_backlight_request(d,d->view->brightness);
        printf("UI_DISPLAY_WAKE touch=consumed audio=unchanged\n");
    }
}
void linux_probe_report(const char *event, int value)
{
    printf("UI_PROBE %s=%d\n",event,value);
}
void linux_control_action(void *context, input_action_t action, int value, uint32_t now)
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
        d->dimmed=false; (void)linux_backlight_request(d,v->brightness);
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
        (void)linux_backlight_request(d,v->brightness);
        printf("UI_SHUTDOWN_PREPARE player=%u owned=%u queued=%u\n",v->application->player->status,v->application->player->owned,v->application->player->queued);
        mic_observe_shutdown(d->microphone,true);
        /* The application owns the notice deadline. Rendering remains in the
         * normal LVGL step while service cleanup keeps progressing. */
    }
    if(v->application->controls->power==CONTROL_STANDBY) {
        d->wake_pending=false;
        d->dimmed=false;
        d->touch->consume_until_release=true;
        (void)linux_backlight_request(d,0);
        printf("UI_STANDBY player=%u owned=%u queued=%u\n",v->application->player->status,v->application->player->owned,v->application->player->queued);
    }
    const char *names[]={"navigate","volume","mute","power-short","power-long"};
    printf("UI_INPUT action=%s delta=%d volume=%u muted=%u power=%u page=%u focus_fm=%u focus_sd=%u\n",
           names[action],value,v->application->controls->volume,v->application->controls->muted,v->application->controls->power,
           v->page,v->focus[RADIO_FM],v->focus[RADIO_SD]);
}
uint32_t linux_tick(void)
{
    struct timespec now;
    clock_gettime(CLOCK_MONOTONIC,&now);
    return (uint32_t)((uint64_t)now.tv_sec*1000+now.tv_nsec/1000000);
}
