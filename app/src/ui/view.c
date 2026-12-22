#include "src/ui/screens/internal.h"

static void update_header_clock(radio_view_t *v)
{
    const char *clock=v->clock[0]?v->clock:"--:--";
    if(v->clock_label && strcmp(lv_label_get_text(v->clock_label),clock))
        lv_label_set_text(v->clock_label,clock);
}

void radio_view_init(radio_view_t *v, app_runtime_t *application,
                     const radio_catalog_t *catalog)
{
    memset(v,0,sizeof(*v));
    browser_view_init(&v->browser,application);
    v->browser_resources_safe=true;
    v->browser_return=PAGE_SETTINGS;
    v->application=application;
    v->player=app_runtime_player_snapshot(application);
    v->controls=app_runtime_controls_snapshot(application);
    v->catalog=catalog;
    v->radio_tab=RADIO_FM;
    v->fm_draft=98700;
    v->brightness=80; v->timeout_seconds=60;
    v->music_tab=RADIO_CD;
    v->microphone_status.safe=true;
    v->screen=lv_screen_active();
    lv_obj_set_user_data(v->screen,v);
    v->dirty=true;
    radio_view_refresh(v);
}
void radio_view_input(void *context, input_action_t action, int value, uint32_t now)
{
    radio_view_t *v=context;
    app_runtime_control(v->application,action,value,now);
    v->controls=app_runtime_controls_snapshot(v->application);
    if(v->controls.power!=CONTROL_AWAKE) ui_form_close(&v->form);
    if(v->form.root) return;
    if(action!=INPUT_NAVIGATE || v->controls.power!=CONTROL_AWAKE) return;
    if(v->page==PAGE_DETAIL && v->detail==EQUALIZER_DETAIL && !v->legacy_presets) {
        int id=eq_identify(&v->eq);
        int64_t next=(id==EQ_CUSTOM?0:id)+(int64_t)value;
        id=next<0?0:next>=EQ_CUSTOM?EQ_CUSTOM-1:(int)next;
        app_runtime_factory(v->application,(unsigned)id);
        v->preset_list=NULL;
        v->preset_scroll=id>2?(id-2)*52:0;
        v->dirty=true;
        return;
    }
    if(v->page==PAGE_RADIO && v->station_carousel.track) {
        unsigned count=v->station_carousel.count;
        if(count) {
            unsigned next=0;
            while(next+1<count && v->station_order[next]!=v->focus[v->radio_tab]) ++next;
            if(v->station_order[next]!=v->focus[v->radio_tab]) next=0;
            int64_t wanted=(int64_t)next+value;
            next=(unsigned)(wanted<0?0:wanted>=count?count-1:wanted);
            v->focus[v->radio_tab]=v->station_order[next];
            station_carousel_focus(&v->station_carousel,next);
        }
        return;
    }
    if(v->page==PAGE_MUSIC && v->music_tab==RADIO_CD && v->cd_list) {
        lv_obj_scroll_by(v->cd_list,0,-value*54,LV_ANIM_ON);
        return;
    }
    if(v->page==PAGE_MUSIC && v->music_tab==RADIO_SD && v->sd_list) {
        lv_obj_scroll_by(v->sd_list,0,-value*64,LV_ANIM_ON); return;
    }
    unsigned *focus=NULL,count=0;
    if(v->page==PAGE_MUSIC) {
        radio_source_t source=v->music_tab;
        focus=&v->focus[source];
        count=v->catalog->sources[source].count;
        if(v->page==PAGE_MUSIC && source!=RADIO_CD && count>3) count=3;
    } else if(v->page==PAGE_SETTINGS) { focus=&v->settings_focus; count=app_runtime_youtube_available(v->application)?13:12; }
    if(!focus || !count) return;
    int64_t next=(int64_t)*focus+value;
    *focus=(unsigned)(next<0?0:next>=count?count-1:next);
    if(v->page==PAGE_SETTINGS && v->settings_list)
        lv_obj_scroll_to_y(v->settings_list,v->settings_focus>=6?(v->settings_focus-5)*60:0,LV_ANIM_OFF);
    v->dirty=true;
}
static void overlays(radio_view_t *v)
{
    const controls_t *c=&v->controls;
    if(c->power!=CONTROL_AWAKE) {
        lv_obj_t *cover=ui_panel(v->screen,0,0,1024,600,UI_PAPER);
        lv_obj_add_flag(cover,LV_OBJ_FLAG_CLICKABLE);
        if(c->power==CONTROL_STANDBY) lv_obj_add_event_cb(cover,screen_on_action,LV_EVENT_CLICKED,(void *)(intptr_t)WAKE);
        ui_text(cover,c->power==CONTROL_STANDBY?"Standby":"Arresto in corso",
                240,220,640,&radio_font_28,UI_INK);
        ui_text(cover,c->power==CONTROL_STANDBY?"Audio fermo. Tocca per tornare senza avviare l'ascolto.":
                "Attendi. Al termine, togli alimentazione se la radio resta accesa.",
                160,290,740,&radio_font_21,UI_MUTED);
    } else if(c->volume_visible) {
        lv_obj_t *box=ui_panel(v->screen,320,364,384,84,UI_SURFACE);
        lv_obj_remove_flag(box,LV_OBJ_FLAG_CLICKABLE);
        lv_obj_set_style_border_width(box,1,0);
        lv_obj_set_style_border_color(box,lv_color_hex(UI_LINE),0);
        lv_obj_set_style_radius(box,10,0);
        char value[48];
        snprintf(value,sizeof(value),"%u%% %s",c->volume,c->muted?"· Muto":"");
        ui_text(box,v->output_state==AUDIO_OUTPUT_BT_ACTIVE?"Volume Bluetooth":
                v->microphone_status.state==MIC_PLAYING?"Volume registrazione":v->fm_real?"Volume radio":"Volume simulato",
                20,10,344,&radio_font_18,UI_MUTED);
        ui_text(box,value,20,36,344,&radio_font_28,UI_INK);
    }
}
app_browser_environment_t radio_view_browser_environment(const radio_view_t *v)
{
    bool same_wifi=v->wifi_available && v->wifi.connected &&
        v->wifi_portal_generation==v->wifi.link_generation &&
        (!v->cellular_available || (v->cellular.wifi_selected && !v->cellular.busy));
    return (app_browser_environment_t){v->browser_audio_enabled,v->browser_resources_safe,
        same_wifi,v->browser.youtube_online};
}
void radio_view_publish_navigation(radio_view_t *v)
{
    app_runtime_cd_visible(v->application,v->page==PAGE_MUSIC && v->music_tab==RADIO_CD);
    app_runtime_capture_visibility(v->application,SERVICE_CAMERA,v->page==PAGE_CAMERA);
    app_runtime_capture_visibility(v->application,SERVICE_MICROPHONE,v->page==PAGE_MICROPHONE);
    app_runtime_preferences_navigation(v->application,
        v->page>=PAGE_CAMERA?PAGE_SETTINGS:
            v->page==PAGE_HOME && v->resume_available?v->resume_page:v->page,
        v->radio_tab,v->music_tab,v->focus[RADIO_FM],v->fm_draft);
}
void radio_view_refresh(radio_view_t *v)
{
    update_header_clock(v);
    v->player=app_runtime_player_snapshot(v->application);
    v->controls=app_runtime_controls_snapshot(v->application);
    bool page_eq=v->page==PAGE_DETAIL && v->detail==EQUALIZER_DETAIL;
    if(!page_eq || v->controls.power!=CONTROL_AWAKE || v->player.status!=PLAYER_PLAYING)
        app_runtime_compare(v->application,false);
    if(page_eq) {
        bool comparing=app_runtime_comparing(v->application);
        eq_state_t state=app_runtime_eq_state(v->application);
        if(comparing!=v->eq_comparing || state!=v->eq_state) v->dirty=true;
        v->eq_comparing=comparing;
        v->eq_state=state;
    }
    radio_preferences_t preferences=app_runtime_preferences_snapshot(v->application);
    if(memcmp(&preferences.eq,&v->eq,sizeof(v->eq)) || preferences.brightness!=v->brightness ||
       preferences.timeout_seconds!=v->timeout_seconds || preferences.timezone!=v->timezone) {
        v->eq=preferences.eq; v->brightness=preferences.brightness;
        v->timeout_seconds=preferences.timeout_seconds; v->timezone=preferences.timezone; v->dirty=true;
    }
    personal_t personal=app_runtime_personal_snapshot(v->application);
    if(memcmp(&personal,&v->personal,sizeof(personal))) { v->personal=personal; v->dirty=true; }
    bool camera_waiting=app_runtime_capture_transition(v->application,SERVICE_CAMERA).operation!=0;
    bool mic_waiting=app_runtime_capture_transition(v->application,SERVICE_MICROPHONE).operation!=0;
    if(camera_waiting!=v->camera_waiting || mic_waiting!=v->microphone_waiting) {
        v->camera_waiting=camera_waiting;
        v->microphone_waiting=mic_waiting;
        v->dirty=true;
    }
    app_capture_status_t camera=app_runtime_capture_status(v->application,SERVICE_CAMERA);
    app_capture_status_t mic=app_runtime_capture_status(v->application,SERVICE_MICROPHONE);
    if(camera.notice[0] && strcmp(camera.notice,v->camera_status.message)) {
        snprintf(v->camera_status.message,sizeof(v->camera_status.message),"%s",camera.notice);
        v->dirty=true;
    }
    if(mic.notice[0] && strcmp(mic.notice,v->microphone_status.message)) {
        snprintf(v->microphone_status.message,sizeof(v->microphone_status.message),"%s",mic.notice);
        v->dirty=true;
    }
    bool cellular_pending=app_runtime_cellular_pending(v->application);
    if(v->cellular_requested!=cellular_pending) {
        v->cellular_requested=cellular_pending;
        v->dirty=true;
    }
    if(v->page==PAGE_BROWSER || v->browser.root || v->browser.observed.active) {
        if(v->page==PAGE_BROWSER && !v->browser.root && !v->browser.close_requested)
            browser_view_open(&v->browser,v->screen);
        bool youtube=v->browser.youtube_mode;
        browser_view_poll(&v->browser,lv_tick_get());
        app_browser_flow_t flow=app_runtime_browser_flow(v->application);
        v->browser_audio_requested=app_runtime_browser_audio_requested(v->application);
        if(v->browser.root) {
            const char *output=v->output_state==AUDIO_OUTPUT_BT_ACTIVE?"Audio: Bluetooth":
                v->output_state==AUDIO_OUTPUT_JACK?"Audio: jack":
                v->output_state==AUDIO_OUTPUT_EXTERNAL?"Audio: esterni":"Audio: speaker";
            lv_obj_t *label=lv_obj_get_child(v->browser.output_button,0);
            if(strcmp(lv_label_get_text(label),output)) lv_label_set_text(label,output);
            if(v->controls.volume_visible && !youtube) {
                char volume[48];
                snprintf(volume,sizeof(volume),"Volume %u%%%s",v->controls.volume,v->controls.muted?" - Muto":"");
                if(strcmp(lv_label_get_text(v->browser.status),volume)) lv_label_set_text(v->browser.status,volume);
            } else if(!youtube && v->browser.rendered==v->browser.observed.revision &&
                      strcmp(lv_label_get_text(v->browser.status),v->browser.observed.status))
                lv_label_set_text(v->browser.status,v->browser.observed.status);
        }
        if(flow.ready_to_close && browser_view_cleanup(&v->browser)) {
            v->browser_audio_requested=false;
            if(v->browser.portal_mode) {
                v->browser.portal_mode=false;
                v->detail=3;
                v->page=PAGE_DETAIL;
            } else v->page=v->browser_return;
            v->browser.youtube_mode=false;
            v->dirty=true;
        } else return;
    }
    if(app_runtime_media_available(v->application,RADIO_SD)) {
        sd_snapshot_t next=app_runtime_sd_snapshot(v->application);
        sd_play_snapshot_t play=app_runtime_sd_play_snapshot(v->application);
        if(next.revision!=v->sd_status.revision || play.revision!=v->sd_play.revision) {
            v->sd_status=next; v->sd_play=play; v->dirty=true;
        }
    }
    if(v->sd_page_pending && v->sd_list) screen_sd_fill(v);
    if(app_runtime_media_available(v->application,RADIO_CD)) {
        cd_snapshot_t next=app_runtime_cd_snapshot(v->application);
        if(next.revision!=v->cd_status.revision) { v->cd_status=next; v->dirty=true; }
    }
    if(v->controls.power==CONTROL_AWAKE && (v->page==PAGE_RADIO || v->bluetooth_available || v->wifi_list || v->cd_list || v->sd_list || v->settings_list || v->camera_scroll || v->preset_list ||
        (v->page==PAGE_DETAIL && v->detail==EQUALIZER_DETAIL))) {
        lv_indev_t *input=NULL;
        while((input=lv_indev_get_next(input))) {
            if(lv_indev_get_type(input)==LV_INDEV_TYPE_POINTER &&
               lv_indev_get_state(input)==LV_INDEV_STATE_PRESSED) return;
        }
        if(v->wifi_list && lv_obj_is_scrolling(v->wifi_list)) return;
        if(v->bluetooth_list && lv_obj_is_scrolling(v->bluetooth_list)) return;
        if(v->cd_list && lv_obj_is_scrolling(v->cd_list)) return;
        if(v->sd_list && lv_obj_is_scrolling(v->sd_list)) return;
        if(v->settings_list && lv_obj_is_scrolling(v->settings_list)) return;
        if(v->preset_list && lv_obj_is_scrolling(v->preset_list)) return;
        if(v->camera_scroll && lv_obj_is_scrolling(v->camera_scroll)) return;
    }

    if(v->controls.power==CONTROL_AWAKE && v->station_carousel.track &&
       lv_obj_is_scrolling(v->station_carousel.track)) return;
    if(!v->dirty && v->rendered_revision==v->player.revision &&
       v->rendered_controls==v->controls.revision) return;
    if(v->rendered_revision!=v->player.revision && v->player.source==RADIO_FM &&
       v->player.status==PLAYER_PLAYING && fm_frequency_valid(v->player.fm_frequency))
        v->fm_draft=v->player.fm_frequency;
    if(v->preset_list) v->preset_scroll=lv_obj_get_scroll_y(v->preset_list);
    v->preset_list=NULL;
    if(v->cd_list) v->cd_scroll=lv_obj_get_scroll_y(v->cd_list);
    v->cd_list=NULL;
    if(v->sd_list) v->sd_scroll=lv_obj_get_scroll_y(v->sd_list);
    v->sd_list=NULL;
    int32_t wifi_scroll=v->wifi_list?lv_obj_get_scroll_y(v->wifi_list):0;
    v->wifi_list=NULL;
    int32_t bluetooth_scroll=v->bluetooth_list?lv_obj_get_scroll_y(v->bluetooth_list):0;
    v->bluetooth_list=NULL;
    v->fm_slider_label=NULL;
    v->fm_slider=NULL;
    v->display_slider_label=NULL;
    int32_t settings_scroll=v->settings_list?lv_obj_get_scroll_y(v->settings_list):-1;
    int32_t camera_scroll=v->camera_scroll?lv_obj_get_scroll_y(v->camera_scroll):0;
    v->settings_list=NULL;
    v->camera_scroll=NULL;
    v->camera_preview_image=NULL;
    if(v->station_carousel.track)
        v->station_scroll[v->carousel_source]=v->station_carousel.scroll;
    station_carousel_detach(&v->station_carousel);
    lv_obj_clean(v->screen);
    lv_obj_set_style_bg_color(v->screen,lv_color_hex(UI_PAPER),0);
    lv_obj_remove_flag(v->screen,LV_OBJ_FLAG_SCROLLABLE);
    const char *title=v->page==PAGE_HOME || v->page==PAGE_RADIO?"RadioNovelli":
        v->page==PAGE_MUSIC?"Musica":page_eq?"Equalizzatore":"Impostazioni";
    ui_text(v->screen,title,(v->page==PAGE_DETAIL || v->page>=PAGE_CAMERA)?88:24,17,420,&radio_font_28,UI_INK);
    if(v->page==PAGE_DETAIL || v->page>=PAGE_CAMERA) screen_btn(v->screen,"‹",24,8,48,48,false,GO_BACK);
    v->clock_label=ui_text(v->screen,"",918,23,82,&radio_font_18,UI_MUTED);
    lv_obj_set_style_text_align(v->clock_label,LV_TEXT_ALIGN_RIGHT,0);
    update_header_clock(v);
    lv_obj_t *body=ui_panel(v->screen,24,v->page==PAGE_PHOTO?52:80,976,v->page==PAGE_PHOTO?480:368,UI_PAPER);
    if(v->page==PAGE_HOME) screen_home(body,v);
    else if(v->page==PAGE_RADIO) screen_radio_page(v,body);
    else if(v->page==PAGE_MUSIC) screen_source_page(v,body);
    else if(v->page==PAGE_MICROPHONE) microphone_view_render(v,body);
    else if(v->page>=PAGE_CAMERA) camera_view_render(v,body);
    else screen_settings(v,body);
    if(v->wifi_list) lv_obj_scroll_to_y(v->wifi_list,wifi_scroll,LV_ANIM_OFF);
    if(v->bluetooth_list) lv_obj_scroll_to_y(v->bluetooth_list,bluetooth_scroll,LV_ANIM_OFF);
    if(v->settings_list && settings_scroll>=0) lv_obj_scroll_to_y(v->settings_list,settings_scroll,LV_ANIM_OFF);
    if(v->camera_scroll) lv_obj_scroll_to_y(v->camera_scroll,camera_scroll,LV_ANIM_OFF);
    lv_obj_t *mini=ui_panel(v->screen,0,464,1024,68,UI_SURFACE);
    if(v->page==PAGE_PHOTO) lv_obj_add_flag(mini,LV_OBJ_FLAG_HIDDEN);
    const app_player_snapshot_t *p=&v->player;
    if(v->microphone_status.busy && v->microphone_status.state!=MIC_LOADING) {
        ui_text(mini,v->microphone_status.state==MIC_PLAYING?"Registrazione in ascolto":"Registrazione microfono",24,22,370,&radio_font_21,UI_INK);
        ui_text(mini,"Stop dalla pagina Microfono. Uscire ferma l'operazione.",410,25,590,&radio_font_18,UI_MUTED);
    } else if(p->status==PLAYER_STOPPED) {
        if(v->artist_card[0] && v->page==v->artist_origin)
            ui_text(mini,v->artist_card,24,22,960,&radio_font_21,UI_INK);
        else {
            ui_text(mini,"Nessuna riproduzione",24,22,330,&radio_font_21,UI_INK);
            ui_text(mini,"Seleziona una stazione o un brano",370,25,610,&radio_font_18,UI_MUTED);
        }
    } else {
        char now[180];
        char frequency[40];
        const char *name=screen_item_name(v,p->source,p->item);
        char cd_track_name[32];
        if(app_runtime_media_available(v->application,RADIO_CD) && p->source==RADIO_CD && v->cd_status.track) {
            snprintf(cd_track_name,sizeof(cd_track_name),"Traccia %u",v->cd_status.track);
            name=cd_track_name;
            for(unsigned i=0;i<v->cd_status.count;++i)
                if(v->cd_status.tracks[i]==v->cd_status.track && v->cd_status.titles[i][0]) {
                    name=v->cd_status.titles[i]; break;
                }
        }
        if(p->source==RADIO_FM) {
            unsigned khz=p->fm_frequency; int direction=0;
            if(!khz) (void)fm_request_decode(p->item,&khz,&direction);
            snprintf(frequency,sizeof(frequency),"%u,%02u MHz",khz/1000,(khz%1000)/10);
            name=frequency;
            if(v->fm_real && khz) {
                const radio_collection_t *fm=&v->catalog->sources[RADIO_FM];
                for(unsigned i=0;i<fm->count;++i) {
                    if(fm->items[i].frequency_khz==khz && fm->items[i].title) {
                        name=fm->items[i].title;
                        break;
                    }
                }
            }
            if(p->status==PLAYER_PLAYING && v->fm_rds && v->fm_rds->valid &&
               v->fm_rds->frequency==khz) name=v->fm_rds->name;
        }
        const char *status=player_status_text(p->status,p->error);
        if(v->web_real && p->source==RADIO_WEB) {
            if(p->status==PLAYER_PLAYING) status="In ascolto Web";
            else if(p->status==PLAYER_ERROR) {
                switch(p->error) {
                    case PLAYER_WEB_TLS: status="Connessione sicura non riuscita"; break;
                    case PLAYER_WEB_CLOCK: status="Ora da verificare per HTTPS"; break;
                    case PLAYER_WEB_FORMAT: status="Formato non supportato"; break;
                    case PLAYER_WEB_NETWORK: status="Stream interrotto / perdita rete"; break;
                    case PLAYER_WEB_UNREACHABLE: status="URL non raggiungibile"; break;
                    default: status="Errore stream / rete"; break;
                }
            }
            else if(p->status==PLAYER_STARTING) status=p->progress==AUDIO_BUFFERING?"Buffering...":
                p->progress==AUDIO_CONNECTED?"Connesso - attesa audio":"Connessione...";
        }
        if(v->fm_real && p->source==RADIO_FM) {
            if(p->status==PLAYER_PLAYING) status="In ascolto FM";
            else if(p->status==PLAYER_ERROR) status="Errore FM";
        }
        if(v->fm_real && p->source==RADIO_DAB) {
            if(p->status==PLAYER_PLAYING) status="In ascolto DAB";
            else if(p->status==PLAYER_ERROR) status="Errore DAB";
            else if(p->status==PLAYER_STARTING) status="Sintonia DAB...";
        }
        if(app_runtime_media_available(v->application,RADIO_CD) && p->source==RADIO_CD) {
            if(v->cd_status.state==CD_PAUSED) status="Pausa CD";
            else if(p->status==PLAYER_PLAYING) status="In ascolto CD";
            else if(p->status==PLAYER_STARTING) status="Lettura CD...";
            else if(p->status==PLAYER_ERROR) status="Errore CD";
        }
        if((p->source==RADIO_CD || p->source==RADIO_WEB) &&
           p->status!=PLAYER_ERROR && p->status!=PLAYER_STOPPING) {
            if(v->output_state==2) status="Bluetooth: attesa cuffie, audio in pausa";
            else if(v->output_state==3) status="In ascolto Bluetooth (da verificare)";
            else if(v->output_state==4) status="Bluetooth: uscita audio non disponibile";
            else if(v->output_state==1 && p->status==PLAYER_PLAYING) status="In ascolto speaker";
        }
        if(app_runtime_media_available(v->application,RADIO_SD) && p->source==RADIO_SD) {
            if(v->sd_play.paused) status="Pausa microSD";
            else if(p->status==PLAYER_PLAYING) status="In ascolto microSD";
            else if(p->status==PLAYER_STARTING) status="Lettura microSD...";
            else if(p->status==PLAYER_ERROR) status=v->sd_play.video_error==SD_VIDEO_ERROR_RUNTIME?
                "Player video non disponibile":v->sd_play.video_error==SD_VIDEO_ERROR_PLAYBACK?
                "Errore riproduzione video":"Errore file / microSD";
        }
        if(p->source==RADIO_FM && p->status==PLAYER_STARTING) status="Sintonia / ricerca...";
        snprintf(now,sizeof(now),"%s · %s   |   %s",radio_source_name(p->source),name,
            status);
        bool can_recognize=app_runtime_feature_available(v->application,APP_FEATURE_MUSIC) && p->status==PLAYER_PLAYING &&
            (p->source==RADIO_FM || p->source==RADIO_DAB || p->source==RADIO_WEB ||
             p->source==RADIO_SD || p->source==RADIO_CD);
        screen_btn(mini,v->music_result[0]?v->music_result:now,24,10,can_recognize?592:864,48,false,GO_PLAYING);
        if(can_recognize) screen_btn(mini,v->music_query[0]?"Cerca su YouTube":"Riconosci canzone",
            632,10,262,48,false,v->music_query[0]?ARTIST_SEARCH:RECOGNIZE_MUSIC);
        screen_btn(mini,"■",920,10,80,48,false,STOP);
    }
    lv_obj_t *nav=ui_panel(v->screen,0,532,1024,68,UI_PAPER);
    const char *const names[]={"⌂  Home","◉  Radio","♫  Musica","⚙  Impostazioni"};
    for(unsigned i=0;i<4;++i)
        screen_btn(nav,names[i],16+(int)i*252,8,240,52,v->page==(ui_page_t)i||(i==3&&v->page==PAGE_DETAIL),GO_HOME+i);
    overlays(v);
    if(v->update.installing && v->controls.power==CONTROL_AWAKE) {
        lv_obj_t *loading=ui_panel(v->screen,0,0,1024,600,UI_PAPER);
        lv_obj_add_flag(loading,LV_OBJ_FLAG_CLICKABLE);
        lv_obj_t *title=ui_text(loading,"Installazione in corso",112,246,800,&radio_font_28,UI_INK);
        lv_obj_set_style_text_align(title,LV_TEXT_ALIGN_CENTER,0);
        lv_obj_t *status=ui_text(loading,"Attendi la riapertura di RadioNovelli",112,304,800,&radio_font_21,UI_MUTED);
        lv_obj_set_style_text_align(status,LV_TEXT_ALIGN_CENTER,0);
    }
    if(v->sd_play.video && v->sd_play.playing && p->owned && v->controls.power==CONTROL_AWAKE) {
        lv_obj_t *surface=lv_obj_create(v->screen);
        lv_obj_remove_style_all(surface); lv_obj_set_size(surface,1024,600);
        lv_obj_remove_flag(surface,LV_OBJ_FLAG_SCROLLABLE);
        lv_obj_add_flag(surface,LV_OBJ_FLAG_CLICKABLE);
        lv_obj_add_event_cb(surface,screen_video_touch,LV_EVENT_CLICKED,v);
    } else v->video_controls=false;
    v->dirty=false;
    v->rendered_revision=p->revision;
    v->rendered_controls=v->controls.revision;
    lv_obj_update_layout(v->screen);
}
bool radio_view_destroy(radio_view_t *v)
{
    ui_form_close(&v->form);
    station_carousel_detach(&v->station_carousel);
    lv_obj_clean(v->screen);
    lv_obj_set_user_data(v->screen,NULL);
    /* Browser reaping belongs to the supervised service worker.  A retained
     * session must keep its buffers and make display cleanup uncertain. */
    bool browser_safe=!app_runtime_browser_bound(v->application);
    free(v->camera_pixels); v->camera_pixels=NULL;
    return browser_safe;
}
void radio_view_microphone_state(radio_view_t *v,mic_snapshot_t snapshot)
{
    if(snapshot.revision!=v->microphone_status.revision) {
        if(snapshot.count>v->microphone_status.count) v->microphone_selected=snapshot.count-1;
        v->microphone_status=snapshot; v->dirty=true;
    }
}
bool radio_view_camera_state(radio_view_t *v,const cam_snapshot_t *status,
                             const cam_pixels_t *pixels,uint32_t preview_number)
{
    if(!status) {
        v->camera_available=false; v->dirty=true; return true;
    }
    if(!v->camera_pixels) {
        v->camera_pixels=malloc(sizeof(*v->camera_pixels));
        if(!v->camera_pixels) return false;
    }
    if(v->page==PAGE_CAMERA && v->camera_available && v->camera_preview_image &&
       !v->dirty && pixels && preview_number &&
       !memcmp(status,&v->camera_status,sizeof(*status))) {
        memcpy(v->camera_pixels->preview,pixels->preview,CAM_PREVIEW_BYTES);
        v->camera_preview_number=preview_number;
        lv_image_cache_drop(&v->camera_images[CAM_MAX+1]);
        lv_obj_invalidate(v->camera_preview_image);
        return true;
    }
    uint32_t now=lv_tick_get();
    if(v->page==PAGE_CAMERA && pixels && pixels->advanced_gallery &&
       status->state==CAM_SAVE && status->request>v->camera_last_flash) {
        v->camera_last_flash=status->request; v->camera_flash_until=now+130;
    }
    if(status->completed>v->camera_last_completed) {
        v->camera_last_completed=status->completed;
        if(!pixels || !pixels->advanced_gallery) {
            v->camera_flash_until=now+130; v->camera_photo_until=now+950;
        }
    }
    v->camera_available=true;
    v->camera_status=*status;
    if(pixels) memcpy(v->camera_pixels,pixels,sizeof(*pixels));
    v->camera_preview_number=preview_number;
    v->dirty=true;
    return true;
}
void radio_view_network_state(radio_view_t *v,const cellular_state_t *cellular,
                              const wifi_state_t *wifi,const bt_state_t *bluetooth)
{
    bool lte_detail=v->page==PAGE_DETAIL && v->detail==8;
    if(v->cellular_available!=(cellular!=NULL) || (!lte_detail &&
       (v->wifi_available!=(wifi!=NULL) || v->bluetooth_available!=(bluetooth!=NULL)))) v->dirty=true;
    if(cellular) {
        if(!v->cellular_available || memcmp(&v->cellular,cellular,sizeof(*cellular))) v->dirty=true;
        v->cellular=*cellular;
    }
    if(wifi) {
        if(!lte_detail && (!v->wifi_available || memcmp(&v->wifi,wifi,sizeof(*wifi)))) v->dirty=true;
        v->wifi=*wifi;
    }
    if(bluetooth) {
        if(!lte_detail && (!v->bluetooth_available || memcmp(&v->bluetooth,bluetooth,sizeof(*bluetooth)))) v->dirty=true;
        v->bluetooth=*bluetooth;
    }
    v->cellular_available=cellular!=NULL;
    v->wifi_available=wifi!=NULL;
    v->bluetooth_available=bluetooth!=NULL;
}
