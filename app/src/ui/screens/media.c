#include "src/ui/screens/internal.h"
#include "src/ui/video/layout.h"

static lv_obj_t *cd_button(lv_obj_t *parent,const char *text,int x,int y,int w,int h,
                            bool selected,intptr_t action)
{
    lv_obj_t *button=ui_button(parent,text,x,y,w,h,selected,NULL,0);
    /* Transport controls act on press; TOC rows keep CLICKED for scrolling. */
    lv_obj_add_event_cb(button,screen_on_action,LV_EVENT_PRESSED,(void *)action);
    return button;
}
void screen_video_touch(lv_event_t *event)
{
    radio_view_t *v=lv_event_get_user_data(event);
    lv_point_t point;
    lv_indev_get_point(lv_event_get_indev(event),&point);
    video_snapshot_t session=app_runtime_video_snapshot(v->application);
    video_command_t command={.session=session.id};
    if(session.controls && point.x<VIDEO_BACK_W && point.y<VIDEO_BACK_H) command.action=VIDEO_BACK;
    else if(session.controls && point.y>=VIDEO_SEEK_Y-VIDEO_SEEK_PAD &&
            point.y<=VIDEO_SEEK_Y+VIDEO_SEEK_H+VIDEO_SEEK_PAD &&
            point.x>=VIDEO_SEEK_X && point.x<=VIDEO_SEEK_X+VIDEO_SEEK_W) {
        command.action=VIDEO_SEEK_PERCENT;
        command.percent=(unsigned)(point.x-VIDEO_SEEK_X)*100/VIDEO_SEEK_W;
    } else if(!session.controls || point.y<VIDEO_ROW_TOP) command.action=session.controls?VIDEO_HIDE:VIDEO_SHOW;
    else if(point.x<VIDEO_CELL_W) command.action=VIDEO_SEEK_BACK;
    else if(point.x<2*VIDEO_CELL_W) command.action=session.state==VIDEO_PAUSED?VIDEO_RESUME:VIDEO_PAUSE;
    else if(point.x<3*VIDEO_CELL_W) command.action=VIDEO_SEEK_FORWARD;
    else command.action=VIDEO_STOP;
    (void)app_runtime_video_command(v->application,command,lv_tick_get());
}
static void sd_row(lv_event_t *event)
{
    lv_obj_t *target=lv_event_get_target_obj(event);
    radio_view_t *v=lv_obj_get_user_data(lv_obj_get_screen(target));
    unsigned request=(unsigned)(uintptr_t)lv_obj_get_user_data(target);
    unsigned item=request&(SD_MAX_FILES-1);
    if((request>>11)==(v->sd_status.generation&0x1fffffu) && item<v->sd_status.count && (v->sd_status.state==SD_READY || v->sd_status.state==SD_CANCELLED))
        screen_view_play(v,RADIO_SD,sd_item_request(v->sd_status.generation,item),lv_tick_get());
    v->dirty=true;
}
void screen_sd_fill(radio_view_t *v)
{
    if(!v->sd_list) return;
    int32_t y=lv_obj_get_scroll_y(v->sd_list); unsigned first=y>0?(unsigned)y/64:0;
    app_sd_page_t published;
    app_runtime_sd_request_page(v->application,first);
    if(!app_runtime_sd_page(v->application,first,&published)) {
        v->sd_page_pending=true;
        for(unsigned i=0;i<7;++i)
            lv_obj_add_flag(lv_obj_get_child(v->sd_list,(int32_t)i+1),LV_OBJ_FLAG_HIDDEN);
        return;
    }
    v->sd_page_pending=false;
    sd_snapshot_t catalog=published.catalog;
    const sd_item_t *page=published.items;
    v->sd_status=catalog;
    for(unsigned i=0;i<7;++i) {
        lv_obj_t *row=lv_obj_get_child(v->sd_list,(int32_t)i+1);
        unsigned item=first+i; const char *path=page[i].path;
        if(!path[0]) { lv_obj_add_flag(row,LV_OBJ_FLAG_HIDDEN); continue; }
        lv_obj_remove_flag(row,LV_OBJ_FLAG_HIDDEN); lv_obj_set_pos(row,0,(int32_t)item*64);
        lv_obj_set_user_data(row,(void *)(uintptr_t)sd_item_request(catalog.generation,item));
        bool playing=v->player.source==RADIO_SD && v->player.owned && v->sd_play.item==item;
        if(playing) {
            memcpy(v->sd_play_path,page[i].path,sizeof(v->sd_play_path));
            v->sd_play_path[sizeof(v->sd_play_path)-1]=0;
            v->sd_play_path_item=item;
            v->sd_play_path_generation=catalog.generation;
        }
        bool selected=v->sd_selection_valid && v->sd_selection==sd_item_request(catalog.generation,item);
        lv_obj_set_style_border_width(row,selected?2:0,0);
        lv_obj_set_style_border_color(row,lv_color_hex(UI_LINE),0);
        lv_obj_set_style_bg_color(row,lv_color_hex(playing?UI_ACCENT:UI_SURFACE),0);
        const char *name=strrchr(path,'/'); name=name?name+1:path;
        lv_label_set_text(lv_obj_get_child(row,0),name); lv_label_set_text(lv_obj_get_child(row,1),path);
        if(v->sd_status.state==SD_SCANNING) lv_obj_add_state(row,LV_STATE_DISABLED); else lv_obj_remove_state(row,LV_STATE_DISABLED);
    }
}
static void sd_scroll_event(lv_event_t *event) { screen_sd_fill(lv_event_get_user_data(event)); }

void screen_source_page(radio_view_t *v, lv_obj_t *body)
{
    radio_source_t source=v->music_tab;
    for(unsigned i=RADIO_CD;i<=RADIO_SD;++i)
        screen_btn(body,i==RADIO_CD?"CD/DVD":"microSD",(int)(i-RADIO_CD)*152,0,140,48,
            source==(radio_source_t)i,TAB_BASE+i);
    const app_player_snapshot_t *p=&v->player;
    if(source==RADIO_SD && app_runtime_media_available(v->application,RADIO_SD)) {
        sd_snapshot_t *s=&v->sd_status; sd_play_snapshot_t *play=&v->sd_play;
        const char *state=s->state==SD_IDLE?"Apri microSD":s->state==SD_SCANNING?"Ricerca file...":
            s->state==SD_ABSENT?"microSD assente":s->state==SD_ERROR?"Errore di lettura":
            s->state==SD_CANCELLED?"Scansione annullata":"microSD pronta";
        char summary[128]; snprintf(summary,sizeof(summary),"%s · %u file%s",state,s->count,s->truncated?" (limite 2048)":"");
        ui_text(body,summary,0,56,570,&radio_font_21,UI_INK);
        v->sd_list=ui_panel(body,0,94,540,266,UI_PAPER);
        lv_obj_add_flag(v->sd_list,LV_OBJ_FLAG_SCROLLABLE); lv_obj_set_scroll_dir(v->sd_list,LV_DIR_VER);
        lv_obj_set_scrollbar_mode(v->sd_list,LV_SCROLLBAR_MODE_AUTO);
        lv_obj_t *extent=lv_obj_create(v->sd_list); lv_obj_remove_style_all(extent);
        lv_obj_set_size(extent,1,1); lv_obj_set_pos(extent,0,s->count?(int32_t)s->count*64-1:0);
        for(unsigned i=0;i<7;++i) {
            lv_obj_t *row=lv_obj_create(v->sd_list); lv_obj_set_size(row,516,60);
            lv_obj_remove_flag(row,LV_OBJ_FLAG_SCROLLABLE); lv_obj_add_flag(row,LV_OBJ_FLAG_CLICKABLE);
            lv_obj_set_style_pad_all(row,4,0); lv_obj_set_style_border_width(row,0,0);
            lv_obj_t *title=ui_text(row,"",4,0,492,&radio_font_21,UI_INK);
            lv_obj_set_height(title,26); lv_label_set_long_mode(title,LV_LABEL_LONG_DOT);
            lv_obj_t *path=ui_text(row,"",4,27,492,&radio_font_18,UI_MUTED);
            lv_obj_set_height(path,23); lv_label_set_long_mode(path,LV_LABEL_LONG_DOT);
            lv_obj_add_event_cb(row,sd_row,LV_EVENT_CLICKED,NULL);
        }
        lv_obj_update_layout(v->sd_list);
        lv_obj_scroll_to_y(v->sd_list,v->sd_scroll,LV_ANIM_OFF);
        screen_sd_fill(v); lv_obj_add_event_cb(v->sd_list,sd_scroll_event,LV_EVENT_SCROLL,v);
        bool failed=p->source==RADIO_SD && play->failed;
        const char *play_status=!failed?"Speaker interni":
            play->video_error==SD_VIDEO_ERROR_RUNTIME?"Player video non disponibile":
            play->video_error==SD_VIDEO_ERROR_PLAYBACK?"Errore riproduzione video":"Errore file / supporto";
        ui_text(body,play_status,580,56,380,&radio_font_18,failed?UI_INK:UI_MUTED);
        char position[96]; snprintf(position,sizeof(position),"%u:%02u / %u:%02u",play->elapsed/60,play->elapsed%60,play->duration/60,play->duration%60);
        ui_text(body,position,580,88,380,&radio_font_21,UI_INK);
        bool playing=p->source==RADIO_SD && (p->status==PLAYER_PLAYING || p->status==PLAYER_STARTING);
        lv_obj_t *pause=cd_button(body,play->paused?"Riprendi":"Pausa",580,130,118,48,false,play->paused?SD_RESUME:SD_PAUSE);
        if(!playing) lv_obj_add_state(pause,LV_STATE_DISABLED);
        screen_btn(body,"Stop",706,130,118,48,false,STOP);
        lv_obj_t *scan=cd_button(body,s->state==SD_SCANNING?"Annulla":"Rileggi",832,130,128,48,false,s->state==SD_SCANNING?SD_CANCEL:SD_SCAN);
        if(playing) lv_obj_add_state(scan,LV_STATE_DISABLED);
        const char *labels[]={"|‹","‹‹ 10s","10s ››","›|"};
        const intptr_t actions[]={SD_PREVIOUS,SD_SEEK_BACK,SD_SEEK_FORWARD,SD_NEXT};
        for(unsigned i=0;i<4;++i) { lv_obj_t *b=cd_button(body,labels[i],580+(int)i*96,190,88,48,false,actions[i]); if(!playing) lv_obj_add_state(b,LV_STATE_DISABLED); }
        lv_obj_t *repeat=cd_button(body,play->repeat?"Ripeti 1 ON":"Ripeti 1",580,250,180,48,play->repeat,SD_REPEAT);
        lv_obj_t *shuffle=cd_button(body,play->shuffle?"Casuale ON":"Casuale",772,250,188,48,play->shuffle,SD_SHUFFLE);
        if(!playing) { lv_obj_add_state(repeat,LV_STATE_DISABLED); lv_obj_add_state(shuffle,LV_STATE_DISABLED); }
        ui_text(body,s->skipped?"Alcuni percorsi troppo lunghi":"Ripeti 1 = brano corrente",580,316,380,&radio_font_18,UI_MUTED);
        return;
    }
    if(source==RADIO_CD && app_runtime_media_available(v->application,RADIO_CD)) {
        cd_snapshot_t *s=&v->cd_status;
        if(s->state==CD_DVD_OPENING || s->state==CD_DVD_CANCELLED ||
           s->state==CD_DVD_RUNTIME_ERROR || s->state==CD_DVD_READ_ERROR || s->state==CD_DRIVE_ERROR) {
            bool opening=s->state==CD_DVD_OPENING;
            const char *message=opening?"Apertura DVD...":
                s->state==CD_DVD_RUNTIME_ERROR?"Player DVD non disponibile":
                s->state==CD_DVD_READ_ERROR?"DVD illeggibile o non supportato":
                s->state==CD_DRIVE_ERROR?"Lettore CD/DVD non disponibile":"Apertura DVD annullata";
            ui_text(body,message,0,56,540,&radio_font_21,UI_INK);
            screen_btn(body,opening?"Stop":"Rileggi disco",0,130,224,52,false,opening?STOP:DVD_RETRY);
            if(s->state!=CD_DRIVE_ERROR) screen_btn(body,"Espelli",248,130,160,52,false,CD_EJECT);
            return;
        }
        if(s->state==CD_DVD_READY) {
            bool opening=p->source==RADIO_CD && p->status==PLAYER_STARTING;
            bool failed=p->source==RADIO_CD && v->sd_play.failed;
            const char *message=opening?"Apertura DVD...":
                !failed?"DVD-Video":v->sd_play.video_error==SD_VIDEO_ERROR_RUNTIME?
                "Player DVD non disponibile":"Errore riproduzione DVD";
            ui_text(body,message,0,56,540,&radio_font_21,UI_INK);
            screen_btn(body,opening?"Stop":"Riproduci film",0,130,224,52,false,opening?STOP:DVD_PLAY);
            screen_btn(body,"Espelli",248,130,160,52,false,CD_EJECT);
            return;
        }
        const char *state=s->state==CD_IDLE?"Apri CD per leggere il disco":
            s->state==CD_READING?"Lettura disco in corso...":
            s->state==CD_ABSENT?"Nessun disco":
            s->state==CD_WAITING?"Lettore non pronto: attesa disco...":
            s->state==CD_EJECTING?"Espulsione in corso...":
            s->state==CD_REARMING?"Attendi prima di reinserire il disco":
            s->state==CD_ERROR?"Disco illeggibile o non supportato":"Disco audio pronto";
        ui_text(body,state,0,56,560,&radio_font_21,UI_INK);
        if(s->count) {
            v->cd_list=ui_panel(body,0,94,540,266,UI_PAPER);
            lv_obj_add_flag(v->cd_list,LV_OBJ_FLAG_SCROLLABLE);
            lv_obj_set_scroll_dir(v->cd_list,LV_DIR_VER);
            lv_obj_set_scrollbar_mode(v->cd_list,LV_SCROLLBAR_MODE_AUTO);
            for(unsigned i=0;i<s->count;++i) {
                char label[150]; snprintf(label,sizeof(label),"%s%02u  %s  %u:%02u",
                    s->titles[i][0]?"":"Traccia ",
                    s->tracks[i],s->titles[i],s->durations[i]/60,s->durations[i]%60);
                lv_obj_t *row=ui_button(v->cd_list,label,0,(int)i*54,516,50,
                    p->source==RADIO_CD && s->track==s->tracks[i] && p->status==PLAYER_PLAYING,
                    screen_on_action,CD_ROW_BASE+i);
                lv_obj_t *title=lv_obj_get_child(row,0);
                lv_obj_set_height(title,28); lv_label_set_long_mode(title,LV_LABEL_LONG_DOT);
            }
            lv_obj_scroll_to_y(v->cd_list,v->cd_scroll,LV_ANIM_OFF);
        }
        bool playing=p->source==RADIO_CD && (p->status==PLAYER_PLAYING || p->status==PLAYER_STARTING);
        if(!s->count) ui_text(body,s->state==CD_REARMING?
            "Il lettore si sta preparando al prossimo inserimento (20 s).":
            "Inserisci un CD audio o un DVD-Video.",0,170,540,&radio_font_18,UI_MUTED);

        ui_text(body,"Speaker interni",580,56,380,&radio_font_18,UI_MUTED);
        char position[96]; snprintf(position,sizeof(position),"Traccia %02u  %u:%02u / %u:%02u",
            s->track,s->elapsed/60,s->elapsed%60,s->duration/60,s->duration%60);
        ui_text(body,position,580,88,380,&radio_font_21,UI_INK);
        lv_obj_t *pause=cd_button(body,s->state==CD_PAUSED?"Riprendi":"Pausa",580,130,118,48,false,
            s->state==CD_PAUSED?CD_RESUME:CD_PAUSE);
        if(!playing) lv_obj_add_state(pause,LV_STATE_DISABLED);
        screen_btn(body,"Stop",706,130,118,48,false,STOP);
        lv_obj_t *eject=cd_button(body,"Espelli",832,130,128,48,false,CD_EJECT);
        if(s->state==CD_IDLE || s->state==CD_ABSENT || s->state==CD_READING || s->state==CD_EJECTING || s->state==CD_REARMING)
            lv_obj_add_state(eject,LV_STATE_DISABLED);
        lv_obj_t *previous_track=cd_button(body,"|‹",580,190,88,48,false,CD_PREVIOUS);
        lv_obj_t *seek_back=cd_button(body,"‹‹ 10s",676,190,88,48,false,CD_SEEK_BACK);
        lv_obj_t *seek_forward=cd_button(body,"10s ››",772,190,88,48,false,CD_SEEK_FORWARD);
        lv_obj_t *next_track=cd_button(body,"›|",868,190,92,48,false,CD_NEXT);
        if(!playing) {
            lv_obj_add_state(previous_track,LV_STATE_DISABLED);
            lv_obj_add_state(seek_back,LV_STATE_DISABLED);
            lv_obj_add_state(seek_forward,LV_STATE_DISABLED);
            lv_obj_add_state(next_track,LV_STATE_DISABLED);
        }
        cd_button(body,s->repeat?"Ripeti 1 ON":"Ripeti 1",580,250,180,48,s->repeat,CD_REPEAT);
        cd_button(body,s->shuffle?"Casuale ON":"Casuale",772,250,188,48,s->shuffle,CD_SHUFFLE);
        ui_text(body,"Ripeti 1 = traccia corrente",580,316,380,&radio_font_18,UI_MUTED);
        return;
    }
    /* Music remains the U04 fixture until its dedicated milestone. */
    unsigned count=v->catalog->sources[source].count;
    for(unsigned i=0;i<count && i<3;++i) {
        char text[160];
        bool listening=p->status==PLAYER_PLAYING && p->source==source && p->item==i;
        const char *detail=radio_catalog_item(v->catalog,source,i)->detail;
        snprintf(text,sizeof(text),"%.76s\n%.52s\n%s",screen_item_name(v,source,i),detail,listening?"■ In ascolto":"Tocca per ascoltare");
        screen_btn(body,text,0,68+(int)i*92,600,84,v->focus[source]==i,PLAY_BASE+i);
    }
    ui_text(body,"Ascolto",636,82,320,&radio_font_28,UI_INK);
    ui_text(body,p->status==PLAYER_PLAYING && p->source==source?screen_item_name(v,source,p->item):"Seleziona una traccia",636,132,320,&radio_font_21,UI_INK);
    ui_text(body,"Nessun audio reale",636,220,320,&radio_font_18,UI_MUTED);
}
