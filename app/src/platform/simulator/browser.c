#include "src/platform/simulator/internal.h"

int simulator_browser_test(simulator_t *s,const char *directory)
{
    if(!getenv("RADIO_BROWSER_EXECUTABLE")) return 2;
    s->view.browser_audio_enabled=getenv("RADIO_BROWSER_TEST_AUDIO_LEASE")!=NULL;
    for(unsigned cycle=0;cycle<2;cycle++) {
        s->view.browser_resources_safe=false;
        s->view.page=PAGE_SETTINGS; s->view.settings_focus=10; s->view.dirty=true; simulator_pump(s,100);
        simulator_click(s,350,400);
        if(s->view.page!=PAGE_BROWSER) return 2;
        if(!lv_image_cache_is_enabled()) return 2;
        simulator_pump(s,150);
        if(s->view.browser.observed.active) return 2;
        if(lv_obj_has_flag(s->view.browser.startup_youtube,LV_OBJ_FLAG_HIDDEN)) return 2;
        const char *fixture=getenv("RADIO_BROWSER_TEST_URL");
        if(fixture) {
            simulator_click(s,200,80);
            lv_textarea_set_text(s->view.browser.address,fixture);
            simulator_click(s,960,88);
            if(strcmp(s->application.browser_flow.pending_address,fixture)) return 2;
        }
        s->view.browser_resources_safe=true;
        uint32_t started=SDL_GetTicks();
        while(!s->view.browser.observed.frame && SDL_GetTicks()-started<20000) simulator_pump(s,25);
        if(!s->view.browser.observed.frame || s->view.browser.observed.failed) return 2;
        if(s->view.browser_audio_enabled && (!s->player.owned || s->player.source!=RADIO_BROWSER)) return 2;
        if(fixture) {
            started=SDL_GetTicks();
            while(strcmp(s->view.browser.observed.url,fixture) && SDL_GetTicks()-started<8000) simulator_pump(s,25);
            if(strcmp(s->view.browser.observed.url,fixture)) return 2;
        } else if(strcmp(lv_textarea_get_text(s->view.browser.address),"")) return 2;
        if(!simulator_capture(s,directory,cycle?"browser-reopen":"browser-open")) return 2;
        if(getenv("RADIO_BROWSER_TEST_SCROLLBAR")) {
            simulator_drag(s,1000,140,430); simulator_pump(s,400);
            if(s->view.browser.scrollbar_dragging || !s->view.browser.scrollbar_gesture) return 2;
            if(!simulator_capture(s,directory,cycle?"browser-scroll-reopen":"browser-scroll")) return 2;
        }
        if(fixture) simulator_click(s,220,cycle?386:315);
        simulator_click(s,410,32);
        started=SDL_GetTicks();
        while(s->view.browser.observed.frame_height!=216 && SDL_GetTicks()-started<8000) simulator_pump(s,25);
        if(s->view.browser.observed.frame_height!=216) return 2;
        /* Allow compositor and display consumption after input, including
         * slower hosts. The producer now targets 200 ms with backpressure. */
        simulator_click(s,140,373); simulator_pump(s,2500);
        if(!simulator_capture(s,directory,cycle?"browser-password":"browser-keyboard")) return 2;
        if(cycle) {
            kill(s->view.browser.observed.process_id,SIGKILL);
            started=SDL_GetTicks();
            while(s->view.browser.observed.active && SDL_GetTicks()-started<8000) simulator_pump(s,25);
            if(s->view.browser.observed.active) return 2;
            if(s->view.browser_audio_enabled) {
                while(s->view.page!=PAGE_SETTINGS && SDL_GetTicks()-started<8000) simulator_pump(s,25);
                if(s->view.page!=PAGE_SETTINGS || s->player.owned) return 2;
            } else if(!s->view.browser.observed.failed) return 2;
        }
        if(s->view.page==PAGE_BROWSER) simulator_click(s,48,32);
        started=SDL_GetTicks();
        while(s->view.page!=PAGE_SETTINGS && SDL_GetTicks()-started<8000) simulator_pump(s,25);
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

static bool simulator_present(void *context,bool active,bool visible)
{
    *(bool *)context=active && visible;
    return true;
}
int simulator_youtube_test(simulator_t *s)
{
    static youtube_fixture_t fixture;
    bool direct=getenv("RADIO_YOUTUBE_TEST_DIRECT")!=NULL;
    bool presented=false;
    if(direct) {
        s->application.direct_video=true;
        s->application.video_display=(video_display_port_t){&presented,simulator_present};
    }
    browser_view_t *view=&s->view.browser;
    app_runtime_bind_youtube(&s->application,(youtube_search_port_t){&fixture,youtube_fixture_submit,
        youtube_fixture_cancel,youtube_fixture_snapshot});
    view->youtube_online=true;
    s->view.browser_audio_enabled=true;
    s->view.browser_resources_safe=false;
    YOUTUBE_CHECK(player_request(&s->player,RADIO_FM,0,lv_tick_get()));
    s->view.page=PAGE_SETTINGS; s->view.settings_focus=10; s->view.dirty=true;
    simulator_pump(s,100);
    simulator_pump(s,260);
    simulator_click(s,350,400);
    YOUTUBE_CHECK(s->player.owned && s->player.source==RADIO_FM && s->player.status==PLAYER_PLAYING);
    YOUTUBE_CHECK(view->youtube_mode && view->root && !view->observed.active);
    YOUTUBE_CHECK(!lv_obj_has_flag(view->keyboard,LV_OBJ_FLAG_HIDDEN));
    lv_textarea_set_text(view->address,"musica");
    simulator_click(s,910,180);
    YOUTUBE_CHECK(fixture.searches==1 && view->youtube_waiting && !view->observed.active);
    const char *profile=getenv("RADIO_YOUTUBE_TEST_CONFIG");
    if(profile) {
        connected_config_t cfg;
        YOUTUBE_CHECK(connected_config_read(profile,&cfg));
        fixture.result=connected_youtube_search(&cfg,"musica",NULL);
        YOUTUBE_CHECK(fixture.result.state==YOUTUBE_FOUND);
    } else fixture.result=(youtube_search_result_t){.state=YOUTUBE_FOUND,.video_id="dQw4w9WgXcQ"};
    simulator_pump(s,100);
    YOUTUBE_CHECK(view->youtube_resolved && !view->youtube_visible);
    s->view.browser_resources_safe=true;
    uint32_t started=SDL_GetTicks();
    if(direct) {
        youtube_search_result_t same_video=fixture.result;
        for(unsigned cycle=0;cycle<2;++cycle) {
            if(cycle) {
                simulator_click(s,910,180);
                YOUTUBE_CHECK(fixture.searches==2);
                fixture.result=same_video;
            }
            started=SDL_GetTicks();
            while(view->youtube_state!=YOUTUBE_PLAYER_BLOCKED && SDL_GetTicks()-started<12000)
                simulator_pump(s,25);
            YOUTUBE_CHECK(presented && view->youtube_visible && !view->frame.data && s->player.owned);
            simulator_click(s,260,180);
            started=SDL_GetTicks();
            while(view->youtube_state!=YOUTUBE_PLAYER_PLAYING && SDL_GetTicks()-started<5000)
                simulator_pump(s,25);
            YOUTUBE_CHECK(app_runtime_video_snapshot(&s->application).state==VIDEO_PLAYING);
            YOUTUBE_CHECK(!view->youtube_frames && !view->frame.data);
            simulator_click(s,cycle?150:48,30);
            started=SDL_GetTicks();
            while((s->application.display_token || s->player.owned) && SDL_GetTicks()-started<10000)
                simulator_pump(s,25);
            YOUTUBE_CHECK(!presented && !view->youtube_visible && !s->application.display_token && !s->player.owned);
            if(!cycle) YOUTUBE_CHECK(!strcmp(lv_textarea_get_text(view->address),"musica"));
        }
        while(s->view.page==PAGE_BROWSER && SDL_GetTicks()-started<12000) simulator_pump(s,25);
        YOUTUBE_CHECK(!view->root && s->view.page==PAGE_SETTINGS);
        app_runtime_bind_youtube(&s->application,(youtube_search_port_t){0});
        YOUTUBE_CHECK(!s->player.owned);
        YOUTUBE_CHECK(player_request(&s->player,RADIO_FM,0,lv_tick_get()));
        simulator_pump(s,300);
        YOUTUBE_CHECK(s->player.owned && s->player.source==RADIO_FM && s->player.status==PLAYER_PLAYING);
        puts("YOUTUBE_DIRECT_UI PASS FM, Play, Back, Play, Stop, release, voluntary FM");
        return 0;
    }
    while(!view->youtube_submit_frame && SDL_GetTicks()-started<12000) simulator_pump(s,25);
    YOUTUBE_CHECK(view->youtube_submit_frame && view->youtube_visible && s->player.owned);
    pid_t pid=view->observed.process_id;
    simulator_click(s,174,180);
    started=SDL_GetTicks();
    while(!view->youtube_play_frame && SDL_GetTicks()-started<5000) simulator_pump(s,25);
    YOUTUBE_CHECK(view->youtube_play_frame);
    if(getenv("RADIO_YOUTUBE_TEST_VIDEO")) {
        uint32_t intervals[350]={0};
        unsigned previous_count=view->youtube_frames, samples=0;
        uint32_t began=SDL_GetTicks(),last=began;
        while(view->youtube_state!=YOUTUBE_PLAYER_ENDED && SDL_GetTicks()-began<24000) {
            simulator_pump(s,5);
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
        while(s->view.page==PAGE_BROWSER && SDL_GetTicks()-began<30000) simulator_pump(s,25);
        YOUTUBE_CHECK(s->view.page==PAGE_SETTINGS && !s->player.owned && !view->root);
        app_runtime_bind_youtube(&s->application,(youtube_search_port_t){0});
        return 0;
    }
    if(profile) {
        simulator_click(s,174,180);
        started=SDL_GetTicks();
        while(view->youtube_state!=YOUTUBE_PLAYER_PAUSED && SDL_GetTicks()-started<5000) simulator_pump(s,25);
        YOUTUBE_CHECK(view->youtube_state==YOUTUBE_PLAYER_PAUSED);
        simulator_click(s,174,180);
        started=SDL_GetTicks();
        while(view->youtube_state!=YOUTUBE_PLAYER_PLAYING && SDL_GetTicks()-started<5000) simulator_pump(s,25);
        YOUTUBE_CHECK(view->youtube_state==YOUTUBE_PLAYER_PLAYING);
        simulator_pump(s,2100);
        simulator_click(s,174,180);
        started=SDL_GetTicks();
        while(view->youtube_state!=YOUTUBE_PLAYER_ERROR && SDL_GetTicks()-started<5000) simulator_pump(s,25);
        YOUTUBE_CHECK(view->youtube_state==YOUTUBE_PLAYER_ERROR);
        char *report=support_report_collect("0123456789abcdef0123456789abcdef");
        bool retained=report && strstr(report,"YOUTUBE_IFRAME_ERROR attempt=1 code=5") &&
            strstr(report,"YOUTUBE_TRANSITION attempt=1 state=6") &&
            strstr(report,"YOUTUBE_TRANSITION attempt=1 state=5") &&
            strstr(report,"YOUTUBE_FRAMES attempt=1") && strstr(report,"YOUTUBE_MEDIA attempt=1");
        free(report);
        YOUTUBE_CHECK(retained);
    }
    simulator_click(s,48,32);
    YOUTUBE_CHECK(!view->youtube_visible && !strcmp(lv_textarea_get_text(view->address),"musica"));
    YOUTUBE_CHECK(view->observed.process_id==pid && s->player.owned);
    simulator_click(s,910,180);
    YOUTUBE_CHECK(fixture.searches==2 && view->youtube_waiting);
    simulator_click(s,150,32);
    fixture.result=(youtube_search_result_t){.state=YOUTUBE_FOUND,.video_id="dQw4w9WgXcQ"};
    started=SDL_GetTicks();
    while(s->view.page==PAGE_BROWSER && SDL_GetTicks()-started<8000) simulator_pump(s,25);
    YOUTUBE_CHECK(fixture.cancels==1 && s->view.page==PAGE_SETTINGS && !s->player.owned && !view->root);
    YOUTUBE_CHECK(player_request(&s->player,RADIO_FM,0,lv_tick_get()));
    simulator_pump(s,300);
    simulator_click(s,350,400);
    started=SDL_GetTicks();
    while((!view->observed.active || !view->observed.youtube_ready) && SDL_GetTicks()-started<12000) simulator_pump(s,25);
    YOUTUBE_CHECK(view->observed.youtube_ready && s->player.owned && s->player.source==RADIO_FM);
    app_runtime_browser_activity(&s->application,true,lv_tick_get()-60000);
    started=SDL_GetTicks();
    while((!view->youtube_suspended || view->observed.active) && SDL_GetTicks()-started<8000) simulator_pump(s,25);
    YOUTUBE_CHECK(view->youtube_suspended && !view->observed.active && s->player.owned && s->player.source==RADIO_FM);
    simulator_click(s,170,182);
    started=SDL_GetTicks();
    while((!view->observed.active || !view->observed.youtube_ready) && SDL_GetTicks()-started<12000) simulator_pump(s,25);
    YOUTUBE_CHECK(view->observed.active && view->observed.youtube_ready && s->player.owned);
    YOUTUBE_CHECK(kill(view->observed.process_id,SIGKILL)==0);
    started=SDL_GetTicks();
    while((!view->youtube_suspended || view->observed.active) && SDL_GetTicks()-started<8000) simulator_pump(s,25);
    YOUTUBE_CHECK(view->youtube_suspended && !view->observed.active && s->player.owned && s->player.source==RADIO_FM);
    simulator_click(s,48,32);
    simulator_pump(s,100);
    YOUTUBE_CHECK(s->view.page==PAGE_SETTINGS && !view->root && s->player.owned && s->player.source==RADIO_FM);
    app_runtime_bind_youtube(&s->application,(youtube_search_port_t){0});
    puts("YOUTUBE_UI PASS cold search, playback, warm Back, stale result, idle expiry, crash and Stop");
    return 0;
}

#undef YOUTUBE_CHECK
