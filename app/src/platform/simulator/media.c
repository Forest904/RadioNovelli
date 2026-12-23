#include "src/platform/simulator/internal.h"

int simulator_fault_test(simulator_t *s, const char *directory)
{
    simulator_click(s,110,348);
    simulator_click(s,170,250); simulator_pump(s,300);
    if(s->player.status!=PLAYER_PLAYING) return 2;
    s->mock.release_delay=100; s->mock.fail_release=true;
    simulator_click(s,170,250); simulator_pump(s,200);
    if(s->player.status!=PLAYER_FAULT || !s->player.owned) return 2;
    unsigned starts=s->mock.starts;
    if(!simulator_labels_fit(s->view.screen) || !simulator_capture(s,directory,"u07-release-fault")) return 2;
    simulator_click(s,646,566); simulator_click(s,300,190);
    if(s->view.page!=PAGE_MUSIC || s->mock.starts!=starts) return 2;
    simulator_click(s,960,498);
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
int simulator_cd_test(simulator_t *s,const char *directory)
{
    /* The device keeps the Web catalog attached while displaying CD controls. */
    s->view.web=&s->web; s->application.ports.web=&s->web; s->application.ports.web_select=web_catalog_select;
    bool web_selected=s->web.has_selection;
    unsigned web_index=s->web.selected;
    cd_fixture_t fixture={.snapshot={.state=CD_READY,.first=1,.last=10,.count=10,.safe=true,.revision=1}};
    for(unsigned i=0;i<10;++i) { fixture.snapshot.tracks[i]=i+1; fixture.snapshot.durations[i]=155+i*10; }
    strcpy(fixture.snapshot.titles[0],"Prima luce");
    app_runtime_bind_cd(&s->application,(app_cd_port_t){&fixture,cd_fixture_command,cd_fixture_snapshot,NULL},false);
    s->view.dirty=true; simulator_pump(s,100);
    if(s->mock.starts || !simulator_labels_fit(s->view.screen)) return 2;
    simulator_click(s,650,348); /* Home -> CD: browsing must stay silent. */
    if(s->view.page!=PAGE_MUSIC || s->view.music_tab!=RADIO_CD || s->mock.starts) return 2;
    if(!simulator_labels_fit(s->view.screen) || !simulator_capture(s,directory,"u16-cd-toc")) return 2;
    if(!s->view.cd_list || lv_obj_get_child_count(s->view.cd_list)!=10) return 2;
    lv_obj_scroll_to_y(s->view.cd_list,270,LV_ANIM_OFF); simulator_pump(s,50);
    if(lv_obj_get_scroll_y(s->view.cd_list)<200) return 2;
    s->view.dirty=true; simulator_pump(s,80);
    if(lv_obj_get_scroll_y(s->view.cd_list)<200) return 2;
    lv_obj_scroll_to_y(s->view.cd_list,0,LV_ANIM_OFF); simulator_pump(s,50);
    simulator_click(s,80,198); simulator_pump(s,250);
    if(s->player.source!=RADIO_CD || s->player.item!=0 || s->player.status!=PLAYER_PLAYING) return 2;
    fixture.snapshot.state=CD_PLAYING; ++fixture.snapshot.revision; simulator_pump(s,40);
    unsigned pause_before=fixture.commands;
    simulator_click(s,620,235); if(fixture.commands!=pause_before+1 || fixture.last!=CD_CMD_PAUSE) return 2;
    simulator_click(s,620,235); if(fixture.last!=CD_CMD_RESUME) return 2;
    unsigned before=fixture.commands;
    simulator_pointer_event(s,SDL_MOUSEBUTTONDOWN,620,235); simulator_pump(s,35);
    SDL_Event drift={0}; drift.type=SDL_MOUSEMOTION; drift.motion.windowID=s->window_id;
    drift.motion.state=SDL_BUTTON_LMASK; drift.motion.x=641; drift.motion.y=229;
    SDL_PushEvent(&drift); simulator_pump(s,35);
    simulator_pointer_event(s,SDL_MOUSEBUTTONUP,641,229); simulator_pump(s,35);
    if(fixture.commands!=before+1 || fixture.last!=CD_CMD_PAUSE) return 2;
    simulator_click(s,620,235); if(fixture.last!=CD_CMD_RESUME) return 2;
    simulator_click(s,620,295); if(fixture.last!=CD_CMD_PREVIOUS) return 2;
    simulator_click(s,720,295); if(fixture.last!=CD_CMD_SEEK_BACK) return 2;
    simulator_click(s,820,295); if(fixture.last!=CD_CMD_SEEK_FORWARD) return 2;
    simulator_click(s,920,295); if(fixture.last!=CD_CMD_NEXT) return 2;
    simulator_click(s,620,355); if(fixture.last!=CD_CMD_REPEAT || !fixture.snapshot.repeat) return 2;
    simulator_click(s,820,355); if(fixture.last!=CD_CMD_SHUFFLE || !fixture.snapshot.shuffle) return 2;
    if(!simulator_labels_fit(s->view.screen) || !simulator_capture(s,directory,"u17-cd-controls")) return 2;
    simulator_click(s,882,235); if(fixture.last!=CD_CMD_EJECT || fixture.snapshot.state!=CD_ABSENT) return 2;
    simulator_pump(s,200); if(!simulator_labels_fit(s->view.screen) || !simulator_capture(s,directory,"u16-cd-absent")) return 2;
    if(s->web.has_selection!=web_selected || s->web.selected!=web_index) return 2;
    unsigned starts=s->mock.starts;
    fixture.snapshot.state=CD_READY; fixture.snapshot.count=2; ++fixture.snapshot.revision;
    simulator_pump(s,400);
    if(s->mock.starts!=starts+1 || s->player.source!=RADIO_CD || s->player.item!=0) { fprintf(stderr,"CD insertion starts=%u baseline=%u item=%u\n",s->mock.starts,starts,s->player.item); return 2; }
    app_runtime_stop(s->view.application,lv_tick_get()); simulator_pump(s,300);
    ++fixture.snapshot.revision; simulator_pump(s,200);
    if(s->mock.starts!=starts+1) return 2;
    fixture.snapshot.state=CD_ABSENT; fixture.snapshot.count=0; ++fixture.snapshot.revision; simulator_pump(s,100);
    fixture.snapshot.state=CD_DVD_RUNTIME_ERROR; ++fixture.snapshot.revision; simulator_pump(s,100);
    if(!simulator_find_label(s->view.screen,"Player DVD non disponibile") ||
       !simulator_find_label(s->view.screen,"Espelli") || s->mock.starts!=starts+1) return 2;
    simulator_click(s,120,235);
    if(fixture.last!=CD_CMD_REFRESH) return 2;
    fixture.snapshot.state=CD_DVD_READY; fixture.snapshot.dvd_title=3; ++fixture.snapshot.revision; simulator_pump(s,400);
    if(s->mock.starts!=starts+2 || s->player.item!=cd_dvd_request(0,3)) { fprintf(stderr,"DVD insertion starts=%u baseline=%u item=%u\n",s->mock.starts,starts,s->player.item); return 2; }
    puts("CD_UI_TEST_PASS browsing, CD-TEXT, transport, autoplay once per CD/DVD insertion");
    return 0;
}
typedef struct { video_command_t video; sd_play_snapshot_t snapshot; cd_command_t last; unsigned commands; } sd_fixture_t;
static bool fixture_video(void *context,video_command_t command)
{
    sd_fixture_t *s=context;
    s->video=command;
    s->snapshot.session.controls=command.action==VIDEO_SHOW ||
        (s->snapshot.session.controls && command.action!=VIDEO_HIDE);
    ++s->snapshot.revision;
    return true;
}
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
int simulator_sd_test(simulator_t *s,const char *directory)
{
    static sd_catalog_t catalog; static sd_fixture_t fixture; static cd_fixture_t cd;
    pthread_mutex_init(&catalog.lock,NULL);
    catalog.snapshot=(sd_snapshot_t){.state=SD_READY,.count=SD_MAX_FILES,.revision=1};
    for(unsigned i=0;i<SD_MAX_FILES;++i) snprintf(catalog.items[i].path,SD_PATH_SIZE,"Cartella %04u/uguale.wav",i);
    strcpy(catalog.items[1500].path,"Cinema/Un titolo molto lungo con accenti e parole ripetute fino al margine della riga - caffè.mp4");
    catalog.items[1500].kind=SD_VIDEO_FILE;
    fixture.snapshot=(sd_play_snapshot_t){.safe=true,.revision=1,.duration=30};
    app_runtime_bind_local_video(&s->application,&fixture,fixture_video);
    app_runtime_bind_sd(&s->application,(app_sd_port_t){&fixture,sd_fixture_command,sd_fixture_snapshot,
        sd_fixture_scan,sd_fixture_cancel,NULL,&catalog,sd_catalog_port_snapshot,sd_catalog_port_page});
    cd.snapshot=(cd_snapshot_t){.state=CD_READY,.count=2,.revision=1};
    app_runtime_bind_cd(&s->application,(app_cd_port_t){&cd,cd_fixture_command,cd_fixture_snapshot,NULL},false);
    s->view.web=&s->web; s->application.ports.web=&s->web; s->application.ports.web_select=web_catalog_select; bool selected=s->web.has_selection; unsigned web_index=s->web.selected;
    player_request(&s->player,RADIO_FM,0,lv_tick_get()); simulator_pump(s,300);
    unsigned starts=s->mock.starts;
    simulator_click(s,870,348); simulator_pump(s,300);
    if(s->view.music_tab!=RADIO_SD || s->mock.starts!=starts || s->player.source!=RADIO_FM) return 2;
    if(!s->view.sd_list || lv_obj_get_child_count(s->view.sd_list)!=8) return 2;
    lv_obj_scroll_to_y(s->view.sd_list,64*1500,LV_ANIM_OFF); simulator_pump(s,100);
    if((unsigned)(uintptr_t)lv_obj_get_user_data(lv_obj_get_child(s->view.sd_list,1))<1499) return 2;
    pthread_mutex_lock(&catalog.lock);
    lv_obj_scroll_to_y(s->view.sd_list,64*1501,LV_ANIM_OFF);
    pthread_mutex_unlock(&catalog.lock);
    simulator_pump(s,100);
    if(s->view.sd_page_pending || lv_obj_has_flag(lv_obj_get_child(s->view.sd_list,1),LV_OBJ_FLAG_HIDDEN)) return 2;
    lv_obj_scroll_to_y(s->view.sd_list,64*1500,LV_ANIM_OFF);
    if(!simulator_capture(s,directory,"sd-long-video-row")) return 2;
    lv_obj_scroll_to_y(s->view.sd_list,0,LV_ANIM_OFF); simulator_pump(s,100);
    if(!simulator_capture(s,directory,"u18-sd-list")) return 2;
    simulator_click(s,90,200); simulator_pump(s,500);
    if(s->player.source!=RADIO_SD || s->player.item!=0 || s->player.status!=PLAYER_PLAYING) return 2;
    simulator_click(s,620,235); simulator_pump(s,300); if(fixture.last!=CD_CMD_PAUSE) return 2;
    simulator_click(s,620,235); simulator_pump(s,300); if(fixture.last!=CD_CMD_RESUME) return 2;
    simulator_click(s,620,295); if(fixture.last!=CD_CMD_PREVIOUS) return 2;
    simulator_click(s,720,295); if(fixture.last!=CD_CMD_SEEK_BACK) return 2;
    simulator_click(s,820,295); if(fixture.last!=CD_CMD_SEEK_FORWARD) return 2;
    simulator_click(s,920,295); if(fixture.last!=CD_CMD_NEXT) return 2;
    simulator_click(s,620,355); if(fixture.last!=CD_CMD_REPEAT) return 2;
    simulator_click(s,820,355); if(fixture.last!=CD_CMD_SHUFFLE) return 2;
    if(s->web.has_selection!=selected || s->web.selected!=web_index || cd.commands) return 2;
    if(!simulator_capture(s,directory,"u19-sd-controls")) return 2;
    s->view.music_tab=RADIO_CD; s->view.dirty=true; simulator_pump(s,200);
    if(s->player.source!=RADIO_SD || s->player.status!=PLAYER_PLAYING) return 2;
    s->view.music_tab=RADIO_SD; fixture.snapshot.video=true;
    video_session_t video={0};
    video_begin(&video,(video_source_t){.kind=VIDEO_FILE},1);
    video_observe(&video,(video_event_t){.id=1,.state=VIDEO_PLAYING});
    fixture.snapshot.session=video.snapshot; fixture.snapshot.playing=true; ++fixture.snapshot.revision;
    s->view.dirty=true; simulator_pump(s,400);
    simulator_click(s,500,300); simulator_pump(s,100); if(fixture.video.action!=VIDEO_SHOW) return 2;
    simulator_click(s,512,438); simulator_pump(s,100); if(fixture.video.action!=VIDEO_SEEK_PERCENT || fixture.video.percent!=50) return 2;
    simulator_click(s,130,540); simulator_pump(s,100); if(fixture.video.action!=VIDEO_SEEK_BACK) return 2;
    simulator_click(s,900,540); simulator_pump(s,400); if(s->player.owned) return 2;
    fixture.snapshot.video=false; fixture.snapshot.playing=false; fixture.snapshot.failed=true;
    fixture.snapshot.video_error=SD_VIDEO_ERROR_RUNTIME; ++fixture.snapshot.revision;
    s->mock.fail_next=true;
    simulator_click(s,90,200); simulator_pump(s,400);
    if(s->player.status!=PLAYER_ERROR || !simulator_find_label(s->view.screen,"Player video non disponibile") ||
       !s->view.sd_list || !simulator_labels_fit(s->view.screen)) return 2;
    puts("SD_UI_PASS full Web/CD/FM configuration, 2048 virtual rows, browse preserves audio, dispatch, controls");
    return 0;
}
