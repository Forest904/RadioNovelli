#include "src/platform/linux/internal.h"
#include "components/browser/client.h"
#include "components/browser/wayland_runtime.h"

static volatile sig_atomic_t stopping;
atomic_bool backlight_failed;
static void stop_signal(int sig) { (void)sig; stopping=1; }
static const uint8_t *station_thumbnail(void *catalog,const char *id,const fm_rds_t *rds,
                                      size_t *bytes,unsigned *w,unsigned *h)
{
    const connected_thumbnail_t *art=id?connected_catalog_web_image(catalog,id):
        connected_catalog_fm(catalog,rds->name,rds->pi,rds->frequency,NULL);
    if(!art) return NULL;
    *bytes=art->bytes; *w=art->width; *h=art->height; return art->png;
}
int main(int argc, char **argv)
{
    extern int connected_browser_launch(bool youtube,bool wayland);
    if(argc==2 && !strcmp(argv[1],"--connected-browser")) return connected_browser_launch(false,false);
    if(argc==2 && !strcmp(argv[1],"--connected-youtube")) return connected_browser_launch(true,false);
    if(argc==2 && !strcmp(argv[1],"--youtube-wayland")) return connected_browser_launch(true,true);
    if((argc==3 || argc==5) && !strcmp(argv[1],"--install-release"))
        return connected_install_staged(argv[2],argc==5?argv[3]:NULL,argc==5?argv[4]:NULL);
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
        /* Legacy child argv is confined to this adapter. */
        char *end=NULL;
        long title=strtol(argv[4],&end,10);
        if(end==argv[4] || *end || title< -1 || title>99) return LOCAL_VIDEO_SETUP_FAILED;
        local_video_request_t request={.mode=title<0?LOCAL_DVD_PROBE:title?LOCAL_DVD_PLAY:LOCAL_FILE,
            .title=title>0?(unsigned)title:0};
        return local_video_exec(atoi(argv[2]),argv[3],request);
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
    bool connected_session=persistent;
#ifdef RADIO_CONNECTED_RAM_BENCH
    if(!persistent && fm_real) {
        FILE *ro=fopen("/sys/block/mmcblk2/ro","r");
        bool protected=ro && fgetc(ro)=='1';
        if(ro) fclose(ro);
        if(!protected) {
            fprintf(stderr,"RAM_BENCH requires read-only eMMC\n");
            return 1;
        }
        connected_session=true;
        fprintf(stderr,"RAM_BENCH connected=1 preferences=volatile\n");
    }
#endif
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
    lv_tick_set_cb(linux_tick);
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
    if(fm_real) async_audio_bind_controls(&audio_executor,linux_audio_controls_dispatch,&real_audio);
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
        &network_runner,linux_network_operation);
    archive_gate.application=&application;
    mic_service_t *microphone=NULL;
    if(fm_real) { controls.volume=preferences.volume; (void)async_audio_controls(&audio_executor,controls.volume,false); }
    if(probing) touch_probe_init(&probe,linux_probe_report);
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
            capture_runner_microphone_refresh,microphone,linux_microphone_cancel_intent);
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
        application.ports.eq_state=eq_settings_state;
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
        }
        if(connected_session && network_started && linux_network_gate_begin(&network_gate)) {
            (void)network_runner_autoconnect(&network_runner);
            linux_network_gate_poll(&network_gate);
        }
        application.ports.wifi=(wifi_port_t){&network_gate,linux_network_gate_wifi};
        application.ports.cellular=(cellular_port_t){&network_gate,linux_network_gate_cell};
        bluetooth_runner_bind(&bluetooth_runner,&application);
        network_snapshot_t initial_network=network_runner_snapshot(&network_runner);
        radio_view_network_state(&view,network_started?&initial_network.cellular:NULL,
                                 network_started?&initial_network.wifi:NULL,
                                 bluetooth_runner_state(&bluetooth_runner));
        time_status_read(&view.time_status);
        view.web=&web; application.ports.web=&web; application.ports.web_select=web_catalog_select; view.web_real=fm_real;
        if(fm_real) app_runtime_bind_cd(&application,(app_cd_port_t){&cd_audio,linux_cd_view_command,
            linux_cd_view_snapshot,linux_cd_view_snapshot_try},true);
        if(fm_real) app_runtime_bind_local_video(&application,&sd_audio,sd_video_command);
        if(fm_real) app_runtime_bind_sd(&application,(app_sd_port_t){&sd_gate,
            linux_sd_gate_command,linux_sd_gate_snapshot,linux_sd_gate_scan,linux_sd_gate_cancel,
            linux_sd_gate_snapshot_try,&sd_catalog,sd_catalog_port_snapshot,sd_catalog_port_page});
        /* Volatile bench shortcut: navigation/selection only, never autoplay. */
        const char *focus_id=getenv("RADIO_WEB_FOCUS_ID");
        for(unsigned i=0;focus_id && i<web.count;++i) if(!strcmp(focus_id,web.stations[i].id)) {
            (void)web_catalog_select(&web,false,i);
            view.focus[RADIO_WEB]=i;
            view.station_reveal[RADIO_WEB]=true;
            break;
        }
    }
    display_policy.view=&view; display_policy.touch=&touch; display_policy.last_activity=linux_tick();
    if(!probing) { touch.activity=linux_touch_activity; touch.activity_context=&display_policy; }
    input_init(&input,linux_control_action,&display_policy);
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
    if(connected_session && !probing) (void)connected_runner_start(&connected);
    if(connected.started) {
        application.ports.connected_context=&connected;
        application.ports.support_enable=connected_support_enable;
        application.ports.update_request=connected_update_request;
    }
    bool brightness_started=app_runner_start(&brightness_runner,linux_brightness_dispatch,&display_policy);
    if(brightness_started) display_policy.brightness_runner=&brightness_runner;
    else { atomic_store(&backlight_failed,true); stopping=1; }
    time_runner_t time_runner;
    bool time_started=time_runner_start(&time_runner,&view.time_status);
    if(time_started) app_runtime_bind_time(&application,&time_runner,
        linux_runtime_time_submit,linux_runtime_time_snapshot);
    else stopping=1;
    printf("UI_READY U25 shutdown=ordered time_source=%s time_validity=%s sd=WAV_MP3_RO cd=CDDA web=FFmpeg_HTTPS_AAC_HLS wifi=1 slider-scan=4 duration=%lu probe=%u audio=%s autoplay=off\n",probing?"probe":view.time_status.source,probing?"probe":view.time_status.validity,seconds,probing,fm_real?"fm-web-cd-sd-real":"mock");
    if(!probing) { application.ports.display_change=linux_display_change; application.ports.display_context=&display_policy;
        (void)linux_backlight_request(&display_policy,view.brightness); }
    if(!probing) {
        int image=youtube_runtime_open();
        if(image>=0) {
            close(image);
            application.direct_video=linux_display_prepare_wayland(&display);
            if(application.direct_video)
                application.video_display=(video_display_port_t){&display,linux_display_wayland};
            browser_client_direct_video(application.direct_video);
        }
    }
    fm_catalog_runner_start(&fm_runner,&application);
    uint32_t start=linux_tick(),metrics_at=start,loop_max=0;
    bool install_screen_presented=false;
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
    while(!stopping && !touch.failed && (probing || !keys.failed) && (persistent || linux_tick()-start<seconds*1000)) {
        if(atomic_load(&backlight_failed)) { stopping=1; break; }
        uint32_t loop_start=linux_tick();
        network_snapshot_t observed_network=network_runner_snapshot(&network_runner);
        if(music_request_id!=player.request || music_page!=view.page || music_source!=player.source ||
           (player.status!=PLAYER_PLAYING && (view.music_result[0] || view.music_query[0]))) {
            connected_music_cancel(&connected);
            view.music_result[0]=view.music_query[0]=0;
            music_request_id=player.request; music_page=view.page; music_source=player.source;
        }
        if(!probing && linux_tick()-time_refresh_at>=1000) {
            time_refresh_at=linux_tick();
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
            if(memcmp(&view.update,&update,sizeof(update))) {
                bool install_changed=view.update.installing!=update.installing;
                view.update=update;
                if(view.page==PAGE_DETAIL || install_changed) view.dirty=true;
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
                    radio_view_prepare_web_catalog_change(&view);
                    web_catalog_close(&web);
                    web=*incoming; *incoming=(web_catalog_t){0};
                    connected_catalog_free(connected_catalog);
                    connected_catalog=next;
                    application.ports.station_art=station_thumbnail; application.ports.art_context=next;
                    view.focus[RADIO_WEB]=web.has_selection?web.selected:0;
                    view.dirty=true;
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
        if(view.time_status.display_valid && !probing) time_display_clock(view.clock);
        else view.clock[0]=0;
        lv_timer_handler();
        if(!probing) { linux_controls_poll(&keys); input_tick(&input,linux_tick()); }
        struct timespec app_before,app_after;
        clock_gettime(CLOCK_MONOTONIC,&app_before);
        if(!probing) radio_view_publish_navigation(&view);
        app_runtime_step(&application,linux_tick());
        clock_gettime(CLOCK_MONOTONIC,&app_after);
        uint32_t app_us=(uint32_t)((app_after.tv_sec-app_before.tv_sec)*1000000L+
            (app_after.tv_nsec-app_before.tv_nsec)/1000L);
        if(app_us>app_swap_max_us) app_swap_max_us=app_us;
        if(fm_real) {
            if(player.lease_waiting && player.source==RADIO_SD) linux_sd_gate_cancel(&sd_gate);
            linux_sd_gate_poll(&sd_gate);
        }
        if(!probing && app_runtime_wake_if_ready(&application,
           display_policy.wake_pending,fm_catalog_runner_running(&fm_runner))) {
            view.page=PAGE_HOME; view.dirty=true;
            display_policy.wake_pending=false; display_policy.dimmed=false;
            display_policy.last_activity=linux_tick();
            (void)linux_backlight_request(&display_policy,view.brightness);
            printf("UI_WAKE home=1 autoplay=0 player=%u owned=%u\n",player.status,player.owned);
        }
        if(!probing && !view.sd_play.video && app_runtime_display_should_dim(&application,display_policy.dimmed,
           app_runtime_capture_transition(&application,SERVICE_CAMERA).operation!=0,camera_client_busy(camera),app_runtime_capture_blocks(&application,SERVICE_MICROPHONE),
           view.timeout_seconds,linux_tick(),display_policy.last_activity)) {
            display_policy.dimmed=true; (void)linux_backlight_request(&display_policy,0);
            printf("UI_DISPLAY_TIMEOUT player=%u owned=%u audio=unchanged\n",player.status,player.owned);
        }
        bool cd_visible=controls.power==CONTROL_AWAKE && view.page==PAGE_MUSIC && view.music_tab==RADIO_CD;
        if(fm_real && ((cd_page_visible && !cd_visible) || cd_stop_generation!=application.stop_generation)) {
            atomic_fetch_add(&cd_audio.probe_generation,1);
            if(view.sd_play.video && cd_page_visible && !cd_visible && player.source==RADIO_CD)
                app_runtime_stop(&application,linux_tick());
        }
        cd_page_visible=cd_visible; cd_stop_generation=application.stop_generation;
        linux_network_gate_poll(&network_gate);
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
            cellular_port_t cp=(cellular_port_t){&network_gate,linux_network_gate_cell};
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
                scanning && !fm_catalog_runner_released(&fm_runner),linux_tick(),
                &display_policy,linux_control_action,&microphone_archive,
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
                scanning && !fm_catalog_runner_released(&fm_runner),linux_tick(),
                &display_policy,linux_control_action,&archive_gate,
                capture_runner_camera_archive_poll) &&
               !radio_view_camera_state(&view,&camera->status,&camera->pixels,camera->preview_number)) stopping=1;
        }
        if(fm_real && (!async_audio_controls(&audio_executor,controls.volume,controls.muted) ||
                       async_audio_controls_failed(&audio_executor)))
            app_runtime_stop(&application,linux_tick());
        if(fm_real) browser_audio_controls(&browser_audio,controls.volume,controls.muted,view.browser.output);
        if(fm_real) web_audio_controls(&web_audio,controls.volume,controls.muted);
        if(fm_real) cd_audio_controls(&cd_audio,controls.volume,controls.muted);
        if(fm_real) sd_audio_controls(&sd_audio,controls.volume,controls.muted);
        if(persistent && !probing) {
            radio_preferences_t current=app_runtime_preferences_snapshot(&application);
            bool cache_pending=fm_catalog_runner_cache_pending(&fm_runner);
            ui_save_state_t save_state=preferences_runner_step(&preferences_runner,
                &application,current,cache_pending || application.personal.busy,linux_tick());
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
            bool previous_surface=display.wayland;
            app_runtime_browser_flow_step(&application,radio_view_browser_environment(&view),linux_tick());
            if(previous_surface && !display.wayland && touch.pressed) touch.consume_until_release=true;
            if(application.display_uncertain) stopping=1;
            radio_view_refresh(&view);
            if(!view.update.installing) install_screen_presented=false;
            if(view.update.installing && !install_screen_presented && !view.dirty && controls.power==CONTROL_AWAKE) {
                lv_refr_now(NULL);
                connected_update_screen_ready(&connected);
                install_screen_presented=true;
            }
        }
        if(!probing && app_runtime_shutdown_notice_due(&application,linux_tick())) {
            printf("UI_SHUTDOWN_DISPLAY message=Arresto_in_corso\n");
            stopping=1;
        }
        uint32_t elapsed=linux_tick()-loop_start;
        if(elapsed>loop_max) loop_max=elapsed;
        ++loop_count;
        if(linux_tick()-metrics_at>=10000) {
            printf("UI_LOOP_METRICS interval_ms=%u iterations=%u work_max_ms=%u touch_reports=%u player=%u\n",
                linux_tick()-metrics_at,loop_count,loop_max,touch.reports,player.status);
            app_snapshot_t brightness_metrics=brightness_started?
                app_runner_snapshot(&brightness_runner):(app_snapshot_t){0};
            app_snapshot_t time_metrics=time_started?
                time_runner_snapshot(&time_runner).operation:(app_snapshot_t){0};
            printf("UI_APP_METRICS step_max_us=%u brightness_queue_max=%u/%u time_queue_max=%u/%u audio_buffers_bytes=%zu\n",
                app_swap_max_us,brightness_metrics.command_high_water,brightness_metrics.event_high_water,
                time_metrics.command_high_water,time_metrics.event_high_water,
                sizeof(audio_executor.commands)+sizeof(audio_executor.results));
            metrics_at=linux_tick(); loop_max=0; loop_count=0;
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
    uint64_t shutdown_began=linux_tick();
    shutdown_runner_begin(&shutdown_runner,shutdown_began,budgets);
    uint64_t shutdown_report_at=shutdown_began;
    unsigned shutdown_reported=0;
    for(;;) {
        bool finished=shutdown_runner_poll(&shutdown_runner,linux_tick());
        uint64_t now=linux_tick();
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
        (unsigned long long)(linux_tick()-shutdown_began),shutdown_safe);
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
