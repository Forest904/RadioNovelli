#include "src/platform/simulator/internal.h"

atomic_bool quit_requested;
bool simulator_diagnostic_time_submit(void *context,app_command_kind_t kind,
                                    unsigned argument,const char *text)
{ (void)context; (void)kind; (void)argument; (void)text; return true; }
time_status_t simulator_diagnostic_time_snapshot(void *context)
{ (void)context; return (time_status_t){0}; }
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
    uint64_t r06_lifecycle_write_before=r06_testing?simulator_process_write_bytes():0;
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
    SDL_SetEventFilter(simulator_event_filter,&sim);
    printf("Radio4G U04: LVGL 9.3.0, SDL %s, software RGB565, simulated audio only\n",SDL_GetCurrentVideoDriver());
    fflush(stdout);
    int result=0;
    if(r06_testing) result=simulator_r06_budget_test(&sim);
    else if(intent_testing) result=simulator_ui_intent_test(&sim);
    else if(testing) result=simulator_self_test(&sim,argv[2]);
    else if(fault_testing) result=simulator_fault_test(&sim,argv[2]);
    else if(cd_testing) result=simulator_cd_test(&sim,argv[2]);
    else if(sd_testing) result=simulator_sd_test(&sim,argv[2]);
    else if(bt_testing) result=simulator_bluetooth_test(&sim,argv[2]);
    else if(camera_testing) result=simulator_camera_test(&sim,argv[2]);
    else if(microphone_testing) result=simulator_microphone_test(&sim,argv[2]);
    else if(browser_testing) result=simulator_browser_test(&sim,argv[2]);
    else if(youtube_testing) result=simulator_youtube_test(&sim);
    else while(!atomic_load(&quit_requested)) simulator_step(&sim);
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
        uint64_t after=simulator_process_write_bytes();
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
