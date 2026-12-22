#include "src/platform/linux/internal.h"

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
            app_runtime_preferences_snapshot(&application),linux_tick());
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
    if(!s->probing) (void)linux_display_backlight_set(&display_policy,0);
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
    return safe && bt_output_idle() && s->scanner_hardware_safe && s->microphone_safe;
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
    app_runtime_browser_stop(s->application,linux_tick());
    uint32_t began=linux_tick();
    do {
        browser_snapshot_t snapshot=app_runtime_browser_snapshot(s->application,linux_tick());
        if(!snapshot.active && !snapshot.operation.stopping) return true;
        const struct timespec pause={0,5000000}; nanosleep(&pause,NULL);
    } while(linux_tick()-began<8000);
    return false;
}

static bool linux_shutdown_player_ui_work(void *context)
{
    linux_shutdown_state_t *s=context;
    uint32_t began=linux_tick();
    while(s->player->status==PLAYER_STOPPING && linux_tick()-began<15000) {
        player_poll(s->player,linux_tick());
        if(s->player->status!=PLAYER_STOPPING) break;
        const struct timespec pause={0,5000000}; nanosleep(&pause,NULL);
    }
    return s->player->status!=PLAYER_STOPPING;
}

shutdown_result_t linux_shutdown_poll(void *context,shutdown_phase_t phase,bool first)
{
    linux_shutdown_state_t *s=context;
    if(phase==SHUTDOWN_DISPLAY)
        return linux_shutdown_phase(context,phase)?SHUTDOWN_CONFIRMED:SHUTDOWN_UNCERTAIN;
    if(phase==SHUTDOWN_SERVICES) {
        if(first) {
            app_runtime_stop(s->application,linux_tick());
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
            if(s->fm_real) linux_sd_gate_cancel(s->sd_gate);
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
    if(s->audio_failed && s->fm_real) (void)linux_emergency_audio_safe();
    printf("UI_NETWORK_CLEANUP confirmed=%u\n",safe);
    return !safe?SHUTDOWN_UNCERTAIN:
        s->audio_failed?SHUTDOWN_FAILED:SHUTDOWN_CONFIRMED;
}

uint64_t linux_shutdown_clock(void *context)
{ (void)context; return linux_tick(); }
