#include "browser/view.h"
#include "core/wifi.h"
#include "services/support_report.h"
#include "ui/theme.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

enum { BACK=1,PREVIOUS,RELOAD,GO,KEYBOARD,OUTPUT,YOUTUBE,STOP };

enum youtube_stage { SUBMIT=1, RESULT, DOCUMENT, AUDIO_READY, IFRAME, TOUCH, FIRST_FRAME,
                     FIRST_PLAYING_FRAME, SEARCH_FAILED };
static void youtube_timing(browser_view_t *v,enum youtube_stage stage)
{
    static const char *const names[]={NULL,"submit","result","document_ready","audio_ready",
        "iframe_request","player_touch","first_player_frame","first_playing_refresh","search_failed"};
    uint32_t now=lv_tick_get();
    printf("YOUTUBE_TIMING attempt=%u stage=%s monotonic_ms=%u elapsed_ms=%u\n",v->youtube_attempt,
           names[stage],now,now-v->youtube_started_at);
    support_report_remember("YOUTUBE_TIMING attempt=%u stage_code=%u monotonic_ms=%u elapsed_ms=%u",
                            v->youtube_attempt,(unsigned)stage,now,now-v->youtube_started_at);
}

static void youtube_frame_sample(browser_view_t *v,uint32_t now)
{
    v->youtube_frame_sample=now;
    support_report_remember("YOUTUBE_FRAMES attempt=%u monotonic_ms=%u frames=%u gap_ms=%u",
                            v->youtube_attempt,now,v->youtube_frames,v->youtube_frame_gap);
}

static void frame_presented(lv_event_t *e)
{
    browser_view_t *v=lv_event_get_user_data(e);
    if(!v->frame_ack_pending) return;
    if(!v->youtube_mode) {
        if(app_runtime_browser_frame_presented(v->application)) v->frame_ack_pending=false;
        return;
    }
    app_runtime_youtube_release_frame(v->application,false);
    v->frame_ack_pending=false;
    if(v->youtube_visible && !v->youtube_submit_frame) {
        v->youtube_submit_frame=true;
        youtube_timing(v,FIRST_FRAME);
    }
    if(v->youtube_visible && v->youtube_state==YOUTUBE_PLAYER_PLAYING) {
        uint32_t now=lv_tick_get();
        if(v->youtube_last_frame) {
            uint32_t gap=now-v->youtube_last_frame;
            if(gap>v->youtube_frame_gap) v->youtube_frame_gap=gap;
        }
        v->youtube_last_frame=now;
        ++v->youtube_frames;
        if(!v->youtube_play_frame) {
            v->youtube_play_frame=true;
            youtube_timing(v,FIRST_PLAYING_FRAME);
        }
        if(v->youtube_frames==1 || now-v->youtube_frame_sample>=2000) youtube_frame_sample(v,now);
    }
}

static void keyboard(browser_view_t *v,bool show)
{
    /* The address field belongs to LVGL. Only an in-page editor needs
     * Chromium to resize and bring the focused DOM element into view. */
    if(!v->youtube_mode)
        app_runtime_browser_command(v->application,show && v->keyboard_page?"{\"command\":\"keyboard\",\"visible\":true}\n":
                                           "{\"command\":\"keyboard\",\"visible\":false}\n");
    if(show) {
        lv_obj_remove_flag(v->keyboard,LV_OBJ_FLAG_HIDDEN);
    } else {
        lv_obj_add_flag(v->keyboard,LV_OBJ_FLAG_HIDDEN);
    }
}

static void youtube_activity(browser_view_t *v)
{
    v->youtube_activity=lv_tick_get();
    if(v->youtube_suspended && v->youtube_online) v->youtube_rewarm=true;
}

static void youtube_submit(browser_view_t *v)
{
    if(v->close_requested || v->youtube_waiting) return;
    const char *query=lv_textarea_get_text(v->address);
    query+=strspn(query," \r\n\t");
    if(!*query) {
        lv_label_set_text(v->status,"Scrivi cosa vuoi cercare.");
        return;
    }
    youtube_activity(v);
    if(!v->youtube_online) {
        lv_label_set_text(v->status,"Connessione Internet assente.");
        return;
    }
    uint32_t attempt=v->youtube_attempt+1;
    v->youtube_attempt=attempt?attempt:1;
    v->youtube_started_at=lv_tick_get();
    v->youtube_resolved=false;
    v->youtube_waiting=v->youtube_search.submit(v->youtube_search.context,query);
    if(v->youtube_waiting && !v->youtube_audio_intent) {
        v->youtube_audio_intent=true;
        app_runtime_stop(v->application,v->youtube_started_at);
    }
    lv_label_set_text(v->status,v->youtube_waiting?"Ricerca YouTube…":"Connessione Internet assente.");
    v->youtube_audio_reported=false;
    v->youtube_document_reported=false;
    youtube_timing(v,SUBMIT);
}

static void youtube_player_view(browser_view_t *v,bool visible)
{
    if(!visible && v->youtube_visible && v->youtube_frames) youtube_frame_sample(v,lv_tick_get());
    v->youtube_visible=visible;
    lv_obj_add_flag(v->image,LV_OBJ_FLAG_HIDDEN);
    keyboard(v,false);
    if(visible) {
        lv_obj_add_flag(v->address,LV_OBJ_FLAG_HIDDEN);
        lv_obj_add_flag(v->go_button,LV_OBJ_FLAG_HIDDEN);
        lv_obj_add_flag(v->youtube_title,LV_OBJ_FLAG_HIDDEN);
    } else {
        if(v->frame.data) {
            lv_image_set_src(v->image,NULL);
            lv_image_cache_drop(&v->frame);
            v->frame.data=NULL;
        }
        app_runtime_youtube_release_frame(v->application,true);
        v->frame_ack_pending=false;
        lv_obj_remove_flag(v->address,LV_OBJ_FLAG_HIDDEN);
        lv_obj_remove_flag(v->go_button,LV_OBJ_FLAG_HIDDEN);
        lv_obj_remove_flag(v->youtube_title,LV_OBJ_FLAG_HIDDEN);
        lv_label_set_text(v->status,"");
    }
}

static void submit_address(browser_view_t *v,const char *address)
{
    if(!v->observed.frame && !v->observed.failed && !v->audio_wait_failed) {
        if(strlen(address)>=sizeof(v->pending_address)) {
            v->pending_address[0]='\0';
            lv_label_set_text(v->status,"Indirizzo troppo lungo.");
            return;
        }
        snprintf(v->pending_address,sizeof(v->pending_address),"%s",address);
    } else if(!app_runtime_browser_text(v->application,"navigate",address)) {
        lv_label_set_text(v->status,"Indirizzo non inviato. Riprova.");
    }
}

static void action(lv_event_t *e)
{
    browser_view_t *v=lv_obj_get_user_data(lv_obj_get_parent(lv_event_get_target_obj(e)));
    intptr_t id=(intptr_t)lv_event_get_user_data(e);
    if(!v) return;
    if(v->youtube_mode) {
        if(v->close_requested) return;
        if(id==BACK && v->youtube_visible) {
            if(!app_runtime_browser_command(v->application,"{\"command\":\"youtube_clear\"}\n")) {
                browser_view_stop(v,lv_tick_get());
                return;
            }
            youtube_player_view(v,false);
            youtube_activity(v);
        } else if(id==BACK || id==STOP) browser_view_stop(v,lv_tick_get());
        else if(id==GO) { youtube_submit(v); keyboard(v,false); }
        return;
    }
    if(id==BACK && v->observed.video_active)
        app_runtime_browser_command(v->application,"{\"command\":\"video_back\"}\n");
    else if(id==BACK) { v->close_requested=true; app_runtime_browser_stop(v->application,lv_tick_get()); }
    else if(id==OUTPUT) return;
    else if(id==PREVIOUS) app_runtime_browser_command(v->application,"{\"command\":\"previous\"}\n");
    else if(id==RELOAD) app_runtime_browser_command(v->application,"{\"command\":\"reload\"}\n");
    else if(id==GO || id==YOUTUBE) {
        v->address_editing=false;
        if(id==YOUTUBE && v->connected_search) submit_address(v,"https://radio4g.invalid/youtube/");
        else {
            if(id==YOUTUBE) lv_textarea_set_text(v->address,"https://www.youtube.com/");
            submit_address(v,lv_textarea_get_text(v->address));
        }
        keyboard(v,false);
    } else if(id==KEYBOARD) {
        v->address_editing=false;
        v->keyboard_page=true;
        lv_keyboard_set_textarea(v->keyboard,NULL); keyboard(v,true);
    }
}

static void address_focus(lv_event_t *e)
{
    browser_view_t *v=lv_event_get_user_data(e);
    if(v->youtube_mode) youtube_activity(v);
    v->keyboard_page=false;
    v->address_editing=true;
    lv_keyboard_set_textarea(v->keyboard,v->address); keyboard(v,true);
}

static void keyboard_event(lv_event_t *e)
{
    browser_view_t *v=lv_event_get_user_data(e);
    if(lv_event_get_code(e)==LV_EVENT_VALUE_CHANGED && v->keyboard_page) {
        uint32_t selected=lv_buttonmatrix_get_selected_button(v->keyboard);
        const char *key=lv_buttonmatrix_get_button_text(v->keyboard,selected);
        if(!key) return;
        if(!strcmp(key,LV_SYMBOL_BACKSPACE)) app_runtime_browser_text(v->application,"key","Backspace");
        else if(!strcmp(key,LV_SYMBOL_NEW_LINE)) app_runtime_browser_text(v->application,"key","Enter");
        else if(!strcmp(key,LV_SYMBOL_LEFT)) app_runtime_browser_text(v->application,"key","ArrowLeft");
        else if(!strcmp(key,LV_SYMBOL_RIGHT)) app_runtime_browser_text(v->application,"key","ArrowRight");
        else if(!strcmp(key,LV_SYMBOL_OK) || !strcmp(key,LV_SYMBOL_KEYBOARD)) keyboard(v,false);
        else if(strcmp(key,"ABC") && strcmp(key,"abc") && strcmp(key,"1#") && strcmp(key,"+/-"))
            app_runtime_browser_text(v->application,"text",key);
        return;
    }
    if(lv_event_get_code(e)==LV_EVENT_CANCEL) { v->address_editing=false; keyboard(v,false); return; }
    if(lv_event_get_code(e)==LV_EVENT_READY) {
        v->address_editing=false;
        if(v->youtube_mode) youtube_submit(v);
        else if(!v->keyboard_page) submit_address(v,lv_textarea_get_text(v->address));
        keyboard(v,false);
    }
}

static void page_touch(lv_event_t *e)
{
    browser_view_t *v=lv_event_get_user_data(e);
    lv_indev_t *indev=lv_indev_active();
    if(!indev) return;
    lv_point_t point; lv_indev_get_point(indev,&point);
    if(v->youtube_mode && (!v->youtube_visible || !v->frame.data)) return;
    if(!v->youtube_mode && (point.x>=976 || v->scrollbar_gesture)) return;
    if(point.y<120 || point.y>=600) return;
    int x=point.x,y=point.y-120;
    if(v->youtube_mode) {
        x=point.x-v->player_x;
        y=point.y-v->player_y;
        if(x<0 || y<0 || (unsigned)x>=v->player_width || (unsigned)y>=v->player_height) return;
        x=(int)((unsigned)x*v->frame.header.w/v->player_width);
        y=(int)((unsigned)y*v->frame.header.h/v->player_height);
    }
    char command[100];
    snprintf(command,sizeof(command),"{\"command\":\"touch\",\"x\":%d,\"y\":%d}\n",x,y);
    if(v->youtube_mode && !v->youtube_play_frame) youtube_timing(v,TOUCH);
    app_runtime_browser_command(v->application,command);
}

static void scrollbar_pointer(lv_event_t *e)
{
    browser_view_t *v=lv_event_get_user_data(e);
    if(v->youtube_mode) return;
    lv_indev_t *indev=lv_indev_active();
    if(!indev) return;
    lv_point_t point; lv_indev_get_point(indev,&point);
    lv_event_code_t code=lv_event_get_code(e);
    int height=(int)lv_obj_get_height(v->image);
    int y=(int)point.y-120;
    if(y<0) y=0;
    if(y>=height) y=height-1;
    const char *phase=NULL;
    if(code==LV_EVENT_PRESSED) {
        v->scrollbar_gesture=false;
        if(point.x<976 || point.y<120 || point.y>=120+height) return;
        v->scrollbar_dragging=true; v->scrollbar_gesture=true; phase="down";
    } else if(!v->scrollbar_dragging) return;
    else if(code==LV_EVENT_RELEASED || code==LV_EVENT_PRESS_LOST) {
        v->scrollbar_dragging=false; phase="up";
    } else if(code==LV_EVENT_PRESSING) {
        if(y==v->scrollbar_y || lv_tick_get()-v->scrollbar_sent_at<80) return;
        phase="move";
    } else return;
    char command[128];
    snprintf(command,sizeof(command),"{\"command\":\"scrollbar\",\"phase\":\"%s\",\"y\":%d}\n",phase,y);
    app_runtime_browser_command(v->application,command);
    v->scrollbar_y=y; v->scrollbar_sent_at=lv_tick_get();
}

void browser_view_init(browser_view_t *v,app_runtime_t *application)
{
    memset(v,0,sizeof(*v));
    v->application=application;
    (void)app_runtime_browser_create(application);
}

void browser_view_open(browser_view_t *v,lv_obj_t *screen)
{
    if(v->root || v->observed.active) return;
    /* The legacy LVGL configuration disables the image cache. A PNG would
     * otherwise be decoded for every invalidated display area. Keep one
     * 1024x480 ARGB frame (plus overhead) while Browser owns the screen. */
    v->owns_image_cache=!lv_image_cache_is_enabled();
    if(v->owns_image_cache) lv_image_cache_resize(4u*1024u*1024u,true);
    v->close_requested=false; v->rendered=0; v->start_requested=false; v->audio_wait_failed=false;
    v->expected_generation=v->observed.generation+1;
    v->opened_at=lv_tick_get();
    v->root=ui_panel(screen,0,0,1024,600,UI_PAPER);
    lv_display_add_event_cb(lv_obj_get_display(v->root),frame_presented,LV_EVENT_REFR_READY,v);
    lv_obj_set_user_data(v->root,v);
    ui_button(v->root,v->portal_mode||v->youtube_mode?"Indietro":"Back",8,8,88,48,false,action,BACK);
    if(v->youtube_mode) {
        ui_button(v->root,"Stop",104,8,100,48,false,action,STOP);
        v->youtube_title=ui_text(v->root,"Cerca su YouTube",48,100,900,&radio_font_28,UI_INK);
    } else {
        ui_button(v->root,"Pagina <",104,8,126,48,false,action,PREVIOUS);
        ui_button(v->root,"Ricarica",238,8,116,48,false,action,RELOAD);
        ui_button(v->root,"Tastiera",362,8,120,48,false,action,KEYBOARD);
    }
    v->output_button=ui_button(v->root,"Audio: speaker",490,8,174,48,false,action,OUTPUT);
    lv_obj_remove_flag(v->output_button,LV_OBJ_FLAG_CLICKABLE);
    v->status=ui_text(v->root,v->youtube_mode?"":"Attendo arresto audio...",
        v->youtube_mode?224:680,12,v->youtube_mode?256:336,&radio_font_18,UI_MUTED);
    lv_obj_set_height(v->status,44); lv_label_set_long_mode(v->status,LV_LABEL_LONG_DOT);
    v->address=lv_textarea_create(v->root);
    lv_obj_set_pos(v->address,v->youtube_mode?48:8,v->youtube_mode?160:64);
    lv_obj_set_size(v->address,v->youtube_mode?784:896,48);
    lv_textarea_set_one_line(v->address,true);
    lv_textarea_set_max_length(v->address,v->youtube_mode?180:2048);
    lv_textarea_set_placeholder_text(v->address,v->youtube_mode?"Titolo o artista":"Indirizzo o ricerca");
    lv_obj_set_style_text_font(v->address,&radio_font_21,0);
    lv_obj_add_event_cb(v->address,address_focus,LV_EVENT_CLICKED,v);
    v->go_button=ui_button(v->root,v->youtube_mode?"Cerca":"Vai",
        v->youtube_mode?848:912,v->youtube_mode?160:64,v->youtube_mode?128:104,48,false,action,GO);
    if(v->portal_mode) {
        lv_obj_add_state(v->address,LV_STATE_DISABLED);
        lv_obj_add_flag(v->go_button,LV_OBJ_FLAG_HIDDEN);
        lv_obj_add_flag(v->output_button,LV_OBJ_FLAG_HIDDEN);
        ui_button(v->root,"Verifica accesso",490,8,180,48,false,action,BACK);
    }
    v->image=lv_image_create(v->root);
    lv_obj_set_pos(v->image,0,120); lv_obj_set_size(v->image,1024,480);
    lv_obj_add_flag(v->image,LV_OBJ_FLAG_CLICKABLE);
    lv_obj_add_event_cb(v->image,page_touch,LV_EVENT_CLICKED,v);
    lv_obj_add_event_cb(v->image,scrollbar_pointer,LV_EVENT_PRESSED,v);
    lv_obj_add_event_cb(v->image,scrollbar_pointer,LV_EVENT_PRESSING,v);
    lv_obj_add_event_cb(v->image,scrollbar_pointer,LV_EVENT_RELEASED,v);
    lv_obj_add_event_cb(v->image,scrollbar_pointer,LV_EVENT_PRESS_LOST,v);
    v->startup_youtube=ui_button(v->root,"Apri YouTube",48,208,236,64,false,action,YOUTUBE);
    if(v->youtube_mode) {
        lv_obj_add_flag(v->startup_youtube,LV_OBJ_FLAG_HIDDEN);
        lv_obj_add_flag(v->image,LV_OBJ_FLAG_HIDDEN);
        v->youtube_activity=v->opened_at;
        v->youtube_warm_reported=false;
        v->youtube_suspended=!v->youtube_online;
        lv_textarea_set_text(v->address,v->youtube_query);
        v->youtube_query[0]=0;
    } else if(v->portal_mode) {
        lv_obj_add_flag(v->startup_youtube,LV_OBJ_FLAG_HIDDEN);
        snprintf(v->pending_address,sizeof(v->pending_address),"%s",WIFI_PORTAL_HTTP_URL);
    } else if(v->connected_search)
        snprintf(v->pending_address,sizeof(v->pending_address),"%s",
                 "https://radio4g.invalid/youtube/");
    else v->pending_address[0]='\0';
    v->keyboard=lv_keyboard_create(v->root);
    lv_obj_set_align(v->keyboard,LV_ALIGN_TOP_LEFT);
    lv_obj_set_pos(v->keyboard,0,336); lv_obj_set_size(v->keyboard,1024,264);
    static lv_font_t keyboard_font;
    keyboard_font=radio_font_21; keyboard_font.fallback=LV_FONT_DEFAULT;
    lv_obj_set_style_text_font(v->keyboard,&keyboard_font,LV_PART_ITEMS);
    lv_obj_set_style_text_color(v->keyboard,lv_color_hex(UI_INK),LV_PART_ITEMS);
    lv_obj_set_style_bg_color(v->keyboard,lv_color_hex(UI_SURFACE),LV_PART_ITEMS);
    lv_obj_set_style_bg_color(v->keyboard,lv_color_hex(UI_ACCENT),LV_PART_ITEMS|LV_STATE_PRESSED);
    lv_obj_set_style_bg_color(v->keyboard,lv_color_hex(UI_ACCENT),LV_PART_ITEMS|LV_STATE_CHECKED);
    lv_obj_set_style_text_color(v->keyboard,lv_color_hex(UI_INK),LV_PART_ITEMS|LV_STATE_CHECKED);
    lv_obj_set_style_text_color(v->keyboard,lv_color_hex(UI_INK),LV_PART_ITEMS|LV_STATE_PRESSED);
    lv_obj_set_style_bg_opa(v->keyboard,LV_OPA_COVER,LV_PART_ITEMS);
    lv_obj_set_style_border_width(v->keyboard,1,LV_PART_ITEMS);
    lv_obj_set_style_border_color(v->keyboard,lv_color_hex(UI_LINE),LV_PART_ITEMS);
    lv_obj_set_style_pad_all(v->keyboard,6,0);
    lv_obj_add_event_cb(v->keyboard,keyboard_event,LV_EVENT_READY,v);
    lv_obj_add_event_cb(v->keyboard,keyboard_event,LV_EVENT_CANCEL,v);
    lv_obj_add_event_cb(v->keyboard,keyboard_event,LV_EVENT_VALUE_CHANGED,v);
    if(v->youtube_mode) {
        lv_keyboard_set_textarea(v->keyboard,v->address);
        lv_obj_add_event_cb(v->address,address_focus,LV_EVENT_VALUE_CHANGED,v);
        keyboard(v,!v->youtube_autosubmit);
        if(v->youtube_autosubmit) youtube_submit(v);
        v->youtube_autosubmit=false;
    } else keyboard(v,false);
}

void browser_view_stop(browser_view_t *v,uint32_t now)
{
    if(v->close_requested) return;
    if(v->youtube_mode && v->youtube_search.cancel) {
        v->youtube_search.cancel(v->youtube_search.context);
        if(v->youtube_visible) youtube_player_view(v,false);
    }
    v->close_requested=true; app_runtime_browser_stop(v->application,now);
}

static void youtube_suspend(browser_view_t *v,uint32_t now,const char *notice)
{
    v->youtube_suspended=true;
    v->youtube_rewarm=false;
    v->youtube_waiting=false;
    v->youtube_audio_intent=false;
    v->youtube_search.cancel(v->youtube_search.context);
    if(v->youtube_visible) youtube_player_view(v,false);
    if(notice) lv_label_set_text(v->status,notice);
    app_runtime_browser_stop(v->application,now);
}

void browser_view_youtube_released(browser_view_t *v,uint32_t now)
{
    app_runtime_browser_audio_reset(v->application);
    if(!v->youtube_rewarm || !v->youtube_online) return;
    v->youtube_suspended=false;
    v->youtube_rewarm=false;
    v->start_requested=false;
    v->audio_wait_failed=false;
    v->expected_generation=v->observed.generation+1;
    v->opened_at=now;
    v->youtube_warm_reported=false;
}

static void youtube_poll(browser_view_t *v,uint32_t now,bool resources_safe,bool audio_safe)
{
    if(!v->root || v->close_requested) return;
    if(!v->youtube_suspended && !v->youtube_online) {
        browser_view_stop(v,now);
        return;
    }
    if(!v->youtube_suspended && (v->observed.failed || v->audio_wait_failed)) {
        youtube_suspend(v,now,v->audio_wait_failed?"Audio non disponibile. Riprova.":
            "Player non disponibile. Riprova.");
        return;
    }
    if(!v->youtube_suspended && !v->youtube_visible && !v->youtube_waiting &&
       now-v->youtube_activity>=60000) {
        youtube_suspend(v,now,NULL);
        return;
    }
    if(!v->youtube_suspended && resources_safe && !v->start_requested)
        v->start_requested=app_runtime_youtube_open(v->application);
    if(!v->youtube_suspended && v->observed.youtube_ready && !v->youtube_warm_reported) {
        v->youtube_warm_reported=true;
        printf("YOUTUBE_WARM generation=%llu monotonic_ms=%u elapsed_ms=%u\n",
            (unsigned long long)v->observed.generation,now,now-v->opened_at);
    }
    if(v->youtube_waiting) {
        if(v->observed.youtube_ready && !v->youtube_document_reported) {
            v->youtube_document_reported=true;
            youtube_timing(v,DOCUMENT);
        }
        if(audio_safe && !v->youtube_audio_reported) {
            v->youtube_audio_reported=true;
            youtube_timing(v,AUDIO_READY);
        }
        youtube_search_result_t result=v->youtube_search.snapshot(v->youtube_search.context);
        if(result.state==YOUTUBE_FOUND && !v->youtube_resolved) {
            v->youtube_resolved=true;
            youtube_timing(v,RESULT);
            lv_label_set_text(v->status,"Preparazione del player…");
        }
        if(result.state==YOUTUBE_FOUND && v->observed.youtube_ready && audio_safe && !v->youtube_suspended) {
            char command[96];
            snprintf(command,sizeof(command),"{\"command\":\"youtube_play\",\"video\":\"%s\",\"attempt\":%u}\n",
                result.video_id,v->youtube_attempt);
            if(app_runtime_browser_command(v->application,command)) {
                v->youtube_waiting=false;
                v->youtube_submit_frame=v->youtube_play_frame=false;
                v->youtube_frames=v->youtube_last_frame=v->youtube_frame_gap=0;
                v->youtube_state=YOUTUBE_PLAYER_LOADING;
                youtube_player_view(v,true);
                youtube_timing(v,IFRAME);
                lv_label_set_text(v->status,"Caricamento video…");
            }
        } else if(result.state>=YOUTUBE_EMPTY && result.state<=YOUTUBE_UNAVAILABLE) {
            static const char *const errors[]={
                "Nessun video disponibile.", "Connessione Internet assente.",
                "Limite di ricerca raggiunto. Riprova più tardi.", "Ricerca non disponibile. Riprova."
            };
            v->youtube_waiting=false;
            v->youtube_activity=now;
            lv_label_set_text(v->status,errors[result.state-YOUTUBE_EMPTY]);
            youtube_timing(v,SEARCH_FAILED);
        }
    }
    if(v->youtube_visible && v->observed.youtube_attempt==v->youtube_attempt &&
       v->observed.youtube_state!=v->youtube_state) {
        static const char *const notices[]={"", "Caricamento video…", "Tocca Play nel player.",
            "Tocca Play nel player.", "", "In pausa", "Buffering…", "Video terminato",
            "Video non disponibile."};
        v->youtube_state=v->observed.youtube_state;
        if(v->youtube_state!=YOUTUBE_PLAYER_PLAYING) v->youtube_last_frame=0;
        lv_label_set_text(v->status,notices[v->youtube_state]);
        printf("YOUTUBE_PLAYER attempt=%u state=%d monotonic_ms=%u elapsed_ms=%u\n",v->youtube_attempt,
            v->youtube_state,now,now-v->youtube_started_at);
    }
}

static void present_frame(browser_view_t *v)
{
    unsigned width=v->observed.frame_width,height=v->observed.frame_height;
    bool rgb=v->observed.frame_rgb565;
    v->frame=(lv_image_dsc_t){.header={.magic=LV_IMAGE_HEADER_MAGIC,
        .cf=rgb?LV_COLOR_FORMAT_RGB565:LV_COLOR_FORMAT_RAW,.w=width,.h=height,.stride=rgb?width*2u:0},
        .data_size=(uint32_t)v->observed.frame_size,.data=v->observed.frame};
    lv_obj_set_size(v->image,(int32_t)width,(int32_t)height);
    lv_image_set_src(v->image,&v->frame);
    if(v->youtube_mode) {
        unsigned scale=480u*256u/height;
        v->player_width=width*scale/256u;
        v->player_height=height*scale/256u;
        v->player_x=(int)(1024u-v->player_width)/2;
        v->player_y=120+(int)(480u-v->player_height)/2;
        lv_image_set_pivot(v->image,0,0);
        lv_image_set_scale(v->image,scale);
        lv_obj_set_pos(v->image,v->player_x,v->player_y);
    }
    lv_obj_invalidate(v->image);
    v->frame_ack_pending=true;
}

void browser_view_poll(browser_view_t *v,uint32_t now,bool resources_safe,bool audio_safe)
{
    v->observed=app_runtime_browser_snapshot(v->application,now);
    if(v->observed.generation<v->expected_generation) {
        v->observed.frame=NULL; v->observed.active=false; v->observed.failed=false;
        v->observed.youtube_ready=false;
        v->observed.revision=0;
    }
    if(!v->youtube_mode && app_runtime_browser_wait_failed(v->root!=NULL,audio_safe,v->close_requested,
       v->observed.active,v->start_requested,now,v->opened_at)) v->audio_wait_failed=true;
    if(v->youtube_mode) {
        if(v->youtube_audio_intent && !audio_safe && now-v->youtube_started_at>=15000)
            v->audio_wait_failed=true;
        youtube_poll(v,now,resources_safe,audio_safe);
        if(v->root && v->youtube_visible && !v->close_requested && !v->frame_ack_pending &&
           app_runtime_youtube_frame(v->application,v->youtube_attempt,&v->observed)) {
            if(v->frame.data) lv_image_cache_drop(&v->frame);
            lv_obj_remove_flag(v->image,LV_OBJ_FLAG_HIDDEN);
            present_frame(v);
        }
        return;
    }
    if(v->root && audio_safe && !v->close_requested && !v->start_requested &&
       !v->audio_wait_failed && !v->observed.failed)
        v->start_requested=app_runtime_browser_open(v->application,audio_safe,
            v->close_requested,v->start_requested,v->audio_wait_failed || v->observed.failed);
    /* Retain decoded pixels between frames. Release old source bytes only after
     * invalidating the cache, avoiding repeated PNG decode on every UI tick. */
    if(v->observed.frame && v->frame.data && v->frame.data!=v->observed.frame) {
        lv_image_cache_drop(&v->frame);
        app_runtime_browser_frame_retired(v->application);
    }
    if(!v->root) return;
    if(v->observed.frame || v->observed.failed || v->audio_wait_failed)
        lv_obj_add_flag(v->startup_youtube,LV_OBJ_FLAG_HIDDEN);
    if(v->pending_address[0] && v->observed.frame && !v->observed.failed && !v->close_requested) {
        if(app_runtime_browser_text(v->application,"navigate",v->pending_address))
            v->pending_address[0]='\0';
    }
    if(v->audio_wait_failed) lv_label_set_text(v->status,"Risorse audio non rilasciate. Torna con Back e riprova.");
    if(v->observed.revision!=v->rendered) {
        if(!v->audio_wait_failed) lv_label_set_text(v->status,v->observed.status);
        const char *shown_url=!strcmp(v->observed.url,"about:blank")?"":v->observed.url;
        if(!v->address_editing && v->observed.url[0] && strcmp(lv_textarea_get_text(v->address),shown_url))
            lv_textarea_set_text(v->address,shown_url);
        if(v->observed.frame && v->frame.data!=v->observed.frame) {
            present_frame(v);
        }
        v->rendered=v->observed.revision;
    }
}

void browser_view_cleanup_local(browser_view_t *v)
{
    if(v->frame.data) lv_image_cache_drop(&v->frame);
    if(v->root) {
        lv_display_remove_event_cb_with_user_data(lv_obj_get_display(v->root),frame_presented,v);
        lv_obj_delete(v->root);
    }
    if(v->owns_image_cache) lv_image_cache_resize(0,true);
    if(v->youtube_mode) app_runtime_youtube_release_frame(v->application,true);
    v->root=v->image=v->status=v->address=v->keyboard=v->output_button=NULL;
    memset(&v->frame,0,sizeof(v->frame));
    v->rendered=0; v->start_requested=false; v->frame_ack_pending=false;
    v->close_requested=false; v->owns_image_cache=false;
    v->youtube_visible=v->youtube_waiting=v->youtube_suspended=v->youtube_rewarm=false;
    v->youtube_audio_intent=false;
}
bool browser_view_cleanup(browser_view_t *v)
{
    v->observed=app_runtime_browser_snapshot(v->application,lv_tick_get());
    if(v->observed.active || v->observed.operation.stopping) return false;
    browser_view_cleanup_local(v);
    app_runtime_browser_frame_retired(v->application);
    (void)app_runtime_browser_reset(v->application);
    return true;
}
void browser_view_destroy(browser_view_t *v)
{ (void)app_runtime_browser_destroy(v->application); }
