#include "src/ui/screens/camera_view.h"
#include <stdlib.h>
#include "src/ui/theme/theme.h"
#include <stdio.h>
#include <string.h>
enum { SHOOT=1, BARS, GALLERY, CANCEL, FINISH, ZOOM, PREVIOUS, NEXT, DETAILS, BACK_CAMERA, REMOVE, YES, NO, ROTATE, ITEM=100 };
static int selected(radio_view_t *v)
{
    if(v->camera_available) for(unsigned i=0;i<v->camera_status.count;i++)
        if(v->camera_status.records[i].id==v->camera_status.selected) return (int)i;
    return -1;
}
static bool archive_command(radio_view_t *v,unsigned command,unsigned id)
{
    return app_runtime_camera(v->application,command,id);
}
static void action(lv_event_t *e)
{
    radio_view_t *v=lv_obj_get_user_data(lv_obj_get_screen(lv_event_get_target_obj(e)));
    unsigned a=(unsigned)(uintptr_t)lv_event_get_user_data(e); int i=selected(v);
    if(!v->camera_available) return;
    if(a>=ITEM && a<ITEM+v->camera_status.count) {
        if(archive_command(v,CAM_LOAD,v->camera_status.records[a-ITEM].id)) {
            v->camera_zoom=false;
            v->page=PAGE_PHOTO;
        }
    } else switch(a) {
    case SHOOT: case BARS:
        if(!v->camera_waiting && v->camera_status.state!=CAM_CAPTURE && v->camera_status.state!=CAM_SAVE)
            (void)archive_command(v,a==BARS?CAM_PATTERN:CAM_SCENE,0);
        break;
    case GALLERY: v->page=PAGE_GALLERY; break;
    case CANCEL: (void)archive_command(v,CAM_CANCEL,0); break;
    case FINISH: (void)archive_command(v,CAM_FINISH,0); break;
    case ZOOM: v->camera_zoom=!v->camera_zoom; break;
    case PREVIOUS: case NEXT:
        i+=a==PREVIOUS?-1:1;
        if(!v->camera_delete_confirm && i>=0 && (unsigned)i<v->camera_status.count &&
           archive_command(v,CAM_LOAD,v->camera_status.records[i].id)) v->camera_zoom=false;
        break;
    case DETAILS: v->page=PAGE_CAMERA_DETAILS; break;
    case BACK_CAMERA: v->page=PAGE_CAMERA; break;
    case ROTATE:
        if(i>=0 && !v->camera_delete_confirm && v->camera_pixels->advanced_gallery)
            (void)archive_command(v,CAM_ROTATE,v->camera_status.records[i].id);
        break;
    case REMOVE: v->camera_delete_confirm=true; break;
    case NO: v->camera_delete_confirm=false; break;
    case YES:
        if(i>=0) (void)archive_command(v,CAM_DELETE,v->camera_status.records[i].id);
        v->camera_delete_confirm=false; v->page=PAGE_GALLERY; break;
    }
    v->dirty=true;
}
static lv_obj_t *button(lv_obj_t *p,const char *s,int x,int y,int w,unsigned a)
{ return ui_button(p,s,x,y,w,46,false,action,a); }
static lv_obj_t *picture(radio_view_t *v,lv_obj_t *p,unsigned slot,const uint16_t *pixels,unsigned w,unsigned h,int x,int y,unsigned scale)
{
    lv_image_dsc_t *d=&v->camera_images[slot];
    lv_image_cache_drop(d);
    *d=(lv_image_dsc_t){.header={.magic=LV_IMAGE_HEADER_MAGIC,.cf=LV_COLOR_FORMAT_RGB565,.w=w,.h=h,.stride=w*2},.data_size=w*h*2,.data=(const uint8_t *)pixels};
    lv_obj_t *image=lv_image_create(p); lv_image_set_src(image,d);
    lv_image_set_pivot(image,0,0); lv_image_set_scale(image,scale); lv_obj_set_pos(image,x,y);
    return image;
}
static void photo_swipe(lv_event_t *event)
{
    radio_view_t *view=lv_event_get_user_data(event);
    lv_indev_t *input=lv_indev_active();
    if(!input || view->camera_delete_confirm) return;
    lv_point_t point;
    lv_indev_get_point(input,&point);
    if(lv_event_get_code(event)==LV_EVENT_PRESSED) {
        view->camera_swipe_start=point;
        return;
    }
    int dx=point.x-view->camera_swipe_start.x;
    int dy=point.y-view->camera_swipe_start.y;
    int index=selected(view);
    if(index<0 || abs(dx)<70 || abs(dx)<2*abs(dy)) return;
    index+=dx<0?1:-1;
    if(index>=0 && (unsigned)index<view->camera_status.count &&
       archive_command(view,CAM_LOAD,view->camera_status.records[index].id)) {
        view->camera_zoom=false;
        view->dirty=true;
    }
}

static void orient_picture(lv_obj_t *image,unsigned width,unsigned height,
                           unsigned box_width,unsigned box_height,unsigned turns,unsigned scale)
{
    lv_image_set_pivot(image,width/2,height/2);
    lv_image_set_rotation(image,(int32_t)turns*900);
    lv_image_set_scale(image,scale);
    lv_obj_set_pos(image,((int)box_width-(int)width)/2,((int)box_height-(int)height)/2);
}

void camera_view_render(radio_view_t *v,lv_obj_t *body)
{
    if(!v->camera_available) { ui_text(body,"Servizio camera non disponibile",0,0,960,&radio_font_21,UI_INK); return; }
    cam_snapshot_t *s=&v->camera_status; int index=selected(v);
    bool busy=v->camera_waiting || s->state==CAM_CAPTURE || s->state==CAM_SAVE;
    if(v->page==PAGE_GALLERY) {
        char title[180]; snprintf(title,sizeof(title),"%u foto - %.1f / %u MiB%s",s->count,
            s->used/1048576.0,CAM_QUOTA/1048576u,
            v->camera_pixels->gallery_loading || !strncmp(s->message,"Caricamento archivio",19)?
                " - Caricamento":s->corrupt?" - record incompleti o corrotti esclusi":"");
        ui_text(body,title,0,0,750,&radio_font_21,UI_INK); button(body,"Camera",790,0,180,BACK_CAMERA);
        lv_obj_t *grid=ui_panel(body,0,58,976,302,UI_PAPER); lv_obj_add_flag(grid,LV_OBJ_FLAG_SCROLLABLE);
        v->camera_scroll=grid;
        lv_obj_set_scroll_dir(grid,LV_DIR_VER);
        for(unsigned i=0;i<s->count;i++) {
            int x=(int)(i%5)*194,y=(int)(i/5)*166;
            lv_obj_t *box=ui_panel(grid,x,y,160,120,UI_PAPER);
            unsigned turns=v->camera_pixels->orientation[i];
            lv_obj_t *image=picture(v,box,i,v->camera_pixels->thumbs[i],CAM_THUMB_W,CAM_THUMB_H,0,0,256);
            orient_picture(image,CAM_THUMB_W,CAM_THUMB_H,160,120,turns,turns%2?192:256);
            char name[32]; snprintf(name,sizeof(name),"%s %u",s->records[i].pattern?"Barre":"Foto",s->records[i].id);
            button(grid,name,x,y+120,180,ITEM+i);
        }
        return;
    }
    if(v->page==PAGE_CAMERA_DETAILS) {
        button(body,"Camera",770,0,200,BACK_CAMERA);
        char info[5200]; const cam_record_t *r=index>=0?&s->records[index]:NULL;
        snprintf(info,sizeof(info),"%s\nSicurezza inattiva: %s | Stato %u | Richiesta %u / completata %u\n"
            "VGA 640x480 UYVY -> RGB565, BT.601 limited\nPrimo frame e frame dello scatto conservati\n"
            "Barre e resa fotografica richiedono conferma visiva\n%s\nSHA256 %s\nPrimo frame %s\n%s\n%s",
            s->message,s->safe?"confermata":"da verificare",s->state,s->request,s->completed,
            r?r->time:"Nessuno scatto",r?r->hash:"-",r?r->first_hash:"-",r?r->build:"",r?r->controls:"");
        lv_obj_t *scroll=ui_panel(body,0,54,976,314,UI_PAPER); lv_obj_add_flag(scroll,LV_OBJ_FLAG_SCROLLABLE);
        v->camera_scroll=scroll;
        ui_text(scroll,info,0,0,950,&radio_font_18,UI_INK); return;
    }
    if(v->page==PAGE_PHOTO) {
        if(index>=0) {
            lv_obj_t *area=ui_panel(body,0,0,640,480,UI_PAPER);
            lv_obj_remove_flag(area,LV_OBJ_FLAG_SCROLLABLE|LV_OBJ_FLAG_SCROLL_CHAIN);
            lv_obj_add_flag(area,LV_OBJ_FLAG_CLICKABLE|LV_OBJ_FLAG_PRESS_LOCK);
            lv_obj_add_event_cb(area,photo_swipe,LV_EVENT_PRESSED,v);
            lv_obj_add_event_cb(area,photo_swipe,LV_EVENT_RELEASED,v);
            lv_obj_t *image=picture(v,area,CAM_MAX,v->camera_pixels->full,CAM_WIDTH,CAM_HEIGHT,0,0,256);
            orient_picture(image,CAM_WIDTH,CAM_HEIGHT,640,480,
                v->camera_pixels->orientation[index],v->camera_zoom?256:192);
        }
        int x=660;
        button(body,"Camera",x,0,300,BACK_CAMERA); button(body,"Galleria",x,54,300,GALLERY);
        button(body,v->camera_zoom?"Adatta":"Scala 1:1",x,108,300,ZOOM);
        button(body,"Precedente",x,162,145,PREVIOUS); button(body,"Successiva",x+155,162,145,NEXT);
        button(body,"Dettagli",x,216,145,DETAILS);
        if(v->camera_pixels->advanced_gallery) {
            lv_obj_t *rotate=button(body,"Ruota",x+155,216,145,ROTATE);
            if(busy || index<0 || v->camera_delete_confirm) lv_obj_add_state(rotate,LV_STATE_DISABLED);
        }
        button(body,"Elimina",x,270,300,REMOVE);
        if(v->camera_delete_confirm) {
            ui_text(body,"Eliminare questa foto?",x,328,300,&radio_font_18,UI_INK);
            button(body,"Si",x,360,145,YES); button(body,"Annulla",x+155,360,145,NO);
        } else if(busy || s->error) {
            ui_text(body,s->message,x,328,300,&radio_font_18,UI_INK);
        }
        return;
    }
    uint32_t now=lv_tick_get();
    bool show_photo=index>=0 && now<v->camera_photo_until;
    if(show_photo || (index>=0 && s->state!=CAM_PREVIEW && !v->camera_preview_number))
        picture(v,body,CAM_MAX,v->camera_pixels->full,CAM_WIDTH,CAM_HEIGHT,0,0,192);
    else if(v->camera_preview_number && (s->state==CAM_PREVIEW || busy))
        v->camera_preview_image=picture(v,body,CAM_MAX+1,v->camera_pixels->preview,CAM_PREVIEW_W,CAM_PREVIEW_H,0,0,384);
    else ui_text(body,"Avvio anteprima",50,120,410,&radio_font_28,UI_MUTED);
    if(now<v->camera_flash_until) {
        lv_obj_t *flash=ui_panel(body,0,0,480,360,0xffffff);
        lv_obj_set_style_bg_opa(flash,190,0);
        lv_obj_remove_flag(flash,LV_OBJ_FLAG_CLICKABLE);
    }
    int x=505;
    ui_text(body,v->camera_waiting?"Attesa arresto audio e scansione FM":s->message,x,0,470,&radio_font_18,UI_INK);
    ui_text(body,s->persistent?"Foto conservate nella galleria":
        "Foto temporanee: si cancellano spegnendo",x,58,470,&radio_font_18,UI_MUTED);
    lv_obj_t *shoot=button(body,"Scatta",x,116,230,SHOOT);
    lv_obj_t *bars=button(body,"Test barre",x+240,116,230,BARS);
    if(busy || (s->state!=CAM_OFF && s->state!=CAM_READY && s->state!=CAM_PREVIEW)) {
        lv_obj_add_state(shoot,LV_STATE_DISABLED); lv_obj_add_state(bars,LV_STATE_DISABLED); }
    button(body,"Galleria",x,174,230,GALLERY); button(body,"Dettagli test",x+240,174,230,DETAILS);
    button(body,busy?"Annulla e disattiva":"Concludi test",x,232,470,busy?CANCEL:FINISH);
    char count[100]; snprintf(count,sizeof(count),"%u / %u foto - %.1f / %u MiB",s->count,CAM_MAX,s->used/1048576.0,CAM_QUOTA/1048576u);
    ui_text(body,count,x,288,470,&radio_font_18,UI_MUTED);
    ui_text(body,"Scatto e barre fermano l'ascolto",x,88,470,&radio_font_18,UI_MUTED);
    if(index>=0) button(body,"Apri ultimo scatto",x,322,470,ITEM+(unsigned)index);
}
