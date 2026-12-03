#include "browser/view.h"
#include "core/wifi.h"
#include "ui/theme.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

enum { BACK=1,PREVIOUS,RELOAD,GO,KEYBOARD,OUTPUT,YOUTUBE };

static void frame_presented(lv_event_t *e)
{
    browser_view_t *v=lv_event_get_user_data(e);
    /* ACK after LVGL refresh, not merely after assigning compressed pixels. */
    if(v->frame_ack_pending && app_runtime_browser_frame_presented(v->application))
        v->frame_ack_pending=false;
}

static void keyboard(browser_view_t *v,bool show)
{
    /* The address field belongs to LVGL. Only an in-page editor needs
     * Chromium to resize and bring the focused DOM element into view. */
    app_runtime_browser_command(v->application,show && v->keyboard_page?"{\"command\":\"keyboard\",\"visible\":true}\n":
                                       "{\"command\":\"keyboard\",\"visible\":false}\n");
    if(show) {
        lv_obj_remove_flag(v->keyboard,LV_OBJ_FLAG_HIDDEN);
    } else {
        lv_obj_add_flag(v->keyboard,LV_OBJ_FLAG_HIDDEN);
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
        if(!v->keyboard_page) submit_address(v,lv_textarea_get_text(v->address));
        keyboard(v,false);
    }
}

static void page_touch(lv_event_t *e)
{
    browser_view_t *v=lv_event_get_user_data(e);
    lv_indev_t *indev=lv_indev_active();
    if(!indev) return;
    lv_point_t point; lv_indev_get_point(indev,&point);
    if(point.x>=976 || v->scrollbar_gesture) return; /* Never click through a drag. */
    if(point.y<120 || point.y>=600) return;
    char command[100];
    snprintf(command,sizeof(command),"{\"command\":\"touch\",\"x\":%d,\"y\":%d}\n",(int)point.x,(int)point.y-120);
    app_runtime_browser_command(v->application,command);
}

static void scrollbar_pointer(lv_event_t *e)
{
    browser_view_t *v=lv_event_get_user_data(e);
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
    ui_button(v->root,v->portal_mode?"Indietro":"Back",8,8,88,48,false,action,BACK);
    ui_button(v->root,"Pagina <",104,8,126,48,false,action,PREVIOUS);
    ui_button(v->root,"Ricarica",238,8,116,48,false,action,RELOAD);
    ui_button(v->root,"Tastiera",362,8,120,48,false,action,KEYBOARD);
    v->output_button=ui_button(v->root,"Audio: speaker",490,8,174,48,false,action,OUTPUT);
    lv_obj_remove_flag(v->output_button,LV_OBJ_FLAG_CLICKABLE);
    v->status=ui_text(v->root,"Attendo arresto audio...",680,12,336,&radio_font_18,UI_MUTED);
    lv_obj_set_height(v->status,44); lv_label_set_long_mode(v->status,LV_LABEL_LONG_DOT);
    v->address=lv_textarea_create(v->root);
    lv_obj_set_pos(v->address,8,64); lv_obj_set_size(v->address,896,48);
    lv_textarea_set_one_line(v->address,true); lv_textarea_set_max_length(v->address,2048);
    lv_textarea_set_placeholder_text(v->address,"Indirizzo o ricerca");
    lv_obj_set_style_text_font(v->address,&radio_font_21,0);
    lv_obj_add_event_cb(v->address,address_focus,LV_EVENT_CLICKED,v);
    lv_obj_t *go=ui_button(v->root,"Vai",912,64,104,48,false,action,GO);
    if(v->portal_mode) {
        lv_obj_add_state(v->address,LV_STATE_DISABLED);
        lv_obj_add_flag(go,LV_OBJ_FLAG_HIDDEN);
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
    if(v->portal_mode) {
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
    keyboard(v,false);
}

void browser_view_stop(browser_view_t *v,uint32_t now)
{
    v->close_requested=true; app_runtime_browser_stop(v->application,now);
}

void browser_view_poll(browser_view_t *v,uint32_t now,bool audio_safe)
{
    v->observed=app_runtime_browser_snapshot(v->application,now);
    if(v->observed.generation<v->expected_generation) {
        v->observed.frame=NULL; v->observed.active=false; v->observed.failed=false;
        v->observed.revision=0;
    }
    if(app_runtime_browser_wait_failed(v->root!=NULL,audio_safe,v->close_requested,
       v->observed.active,v->start_requested,now,v->opened_at)) v->audio_wait_failed=true;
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
            v->frame=(lv_image_dsc_t){.header={.magic=LV_IMAGE_HEADER_MAGIC,.cf=LV_COLOR_FORMAT_RAW,
                .w=1024,.h=v->observed.frame_height},.data_size=(uint32_t)v->observed.frame_size,.data=v->observed.frame};
            lv_obj_set_height(v->image,(int32_t)v->observed.frame_height);
            lv_image_set_src(v->image,&v->frame); lv_obj_invalidate(v->image);
            v->frame_ack_pending=true;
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
    v->root=v->image=v->status=v->address=v->keyboard=v->output_button=NULL;
    memset(&v->frame,0,sizeof(v->frame));
    v->rendered=0; v->start_requested=false; v->frame_ack_pending=false;
    v->close_requested=false; v->owns_image_cache=false;
}
bool browser_view_cleanup(browser_view_t *v)
{
    v->observed=app_runtime_browser_snapshot(v->application,lv_tick_get());
    if(v->observed.active) return false;
    browser_view_cleanup_local(v);
    app_runtime_browser_frame_retired(v->application);
    (void)app_runtime_browser_reset(v->application);
    return true;
}
void browser_view_destroy(browser_view_t *v)
{ (void)app_runtime_browser_destroy(v->application); }
