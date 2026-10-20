#include "ui/camera_view.h"
#include "ui/theme.h"
#include <stdio.h>
#include <string.h>
enum { SHOOT=1, BARS, GALLERY, CANCEL, FINISH, ZOOM, PREVIOUS, NEXT, DETAILS, BACK_CAMERA, REMOVE, YES, NO, ITEM=100 };
static int selected(radio_view_t *v)
{
    if(v->camera) for(unsigned i=0;i<v->camera->status.count;i++)
        if(v->camera->status.records[i].id==v->camera->status.selected) return (int)i;
    return -1;
}
static bool archive_command(radio_view_t *v,unsigned command,unsigned id)
{
    if(v->archive_command) return v->archive_command(v->archive_context,command,id);
    return camera_client_command(v->camera,command,id);
}
static void action(lv_event_t *e)
{
    radio_view_t *v=lv_obj_get_user_data(lv_obj_get_screen(lv_event_get_target_obj(e)));
    unsigned a=(unsigned)(uintptr_t)lv_event_get_user_data(e); int i=selected(v);
    if(!v->camera) return;
    if(a>=ITEM && a<ITEM+v->camera->status.count) {
        if(archive_command(v,CAM_LOAD,v->camera->status.records[a-ITEM].id)) v->page=PAGE_PHOTO;
    } else switch(a) {
    case SHOOT: case BARS:
        if(!v->camera_request && !camera_client_busy(v->camera)) {
            v->camera_request=a==BARS?CAM_PATTERN:CAM_SCENE; v->camera_wait_at=lv_tick_get();
            player_stop(v->player,lv_tick_get());
        }
        break;
    case GALLERY: v->page=PAGE_GALLERY; break;
    case CANCEL:
        v->camera_request=0; camera_client_command(v->camera,CAM_CANCEL,0); break;
    case FINISH: v->camera_request=0; camera_client_command(v->camera,CAM_FINISH,0); break;
    case ZOOM: v->camera_zoom=!v->camera_zoom; break;
    case PREVIOUS: case NEXT:
        i+=a==PREVIOUS?-1:1;
        if(i>=0 && (unsigned)i<v->camera->status.count)
            (void)archive_command(v,CAM_LOAD,v->camera->status.records[i].id);
        break;
    case DETAILS: v->page=PAGE_CAMERA_DETAILS; break;
    case BACK_CAMERA: v->page=PAGE_CAMERA; break;
    case REMOVE: v->camera_delete_confirm=true; break;
    case NO: v->camera_delete_confirm=false; break;
    case YES:
        if(i>=0) (void)archive_command(v,CAM_DELETE,v->camera->status.records[i].id);
        v->camera_delete_confirm=false; v->page=PAGE_GALLERY; break;
    }
    v->dirty=true;
}
static lv_obj_t *button(lv_obj_t *p,const char *s,int x,int y,int w,unsigned a)
{ return ui_button(p,s,x,y,w,46,false,action,a); }
static void picture(radio_view_t *v,lv_obj_t *p,unsigned slot,const uint16_t *pixels,unsigned w,unsigned h,int x,int y,unsigned scale)
{
    lv_image_dsc_t *d=&v->camera_images[slot];
    lv_image_cache_drop(d);
    *d=(lv_image_dsc_t){.header={.magic=LV_IMAGE_HEADER_MAGIC,.cf=LV_COLOR_FORMAT_RGB565,.w=w,.h=h,.stride=w*2},.data_size=w*h*2,.data=(const uint8_t *)pixels};
    lv_obj_t *image=lv_image_create(p); lv_image_set_src(image,d);
    lv_image_set_pivot(image,0,0); lv_image_set_scale(image,scale); lv_obj_set_pos(image,x,y);
}
void camera_view_render(radio_view_t *v,lv_obj_t *body)
{
    if(!v->camera) { ui_text(body,"Servizio camera non disponibile",0,0,960,&radio_font_21,UI_INK); return; }
    cam_snapshot_t *s=&v->camera->status; int index=selected(v);
    bool busy=v->camera_request || camera_client_busy(v->camera);
    if(v->page==PAGE_GALLERY) {
        char title[180]; snprintf(title,sizeof(title),"%u foto - %.1f / %u MiB%s",s->count,s->used/1048576.0,CAM_QUOTA/1048576u,s->corrupt?" - record incompleti o corrotti esclusi":"");
        ui_text(body,title,0,0,750,&radio_font_21,UI_INK); button(body,"Camera",790,0,180,BACK_CAMERA);
        lv_obj_t *grid=ui_panel(body,0,58,976,302,UI_PAPER); lv_obj_add_flag(grid,LV_OBJ_FLAG_SCROLLABLE);
        v->camera_scroll=grid;
        lv_obj_set_scroll_dir(grid,LV_DIR_VER);
        for(unsigned i=0;i<s->count;i++) {
            int x=(int)(i%5)*194,y=(int)(i/5)*166;
            picture(v,grid,i,v->camera->pixels.thumbs[i],CAM_THUMB_W,CAM_THUMB_H,x,y,256);
            char name[32]; snprintf(name,sizeof(name),"%s %u",s->records[i].pattern?"Barre":"Foto",s->records[i].id);
            button(grid,name,x,y+120,180,ITEM+i);
        }
        return;
    }
    if(v->page==PAGE_CAMERA_DETAILS) {
        button(body,"Camera",770,0,200,BACK_CAMERA);
        char info[5200]; const cam_record_t *r=index>=0?&s->records[index]:NULL;
        snprintf(info,sizeof(info),"%s\nSicurezza inattiva: %s | Stato %u | Richiesta %u / completata %u\n"
            "VGA 640x480 UYVY -> RGB565, BT.601 limited\nPrimo frame e frame 10 conservati: assestamento da qualificare\n"
            "Barre e resa fotografica richiedono conferma visiva\n%s\nSHA256 %s\nPrimo frame %s\n%s\n%s",
            s->message,s->safe?"confermata":"da verificare",s->state,s->request,s->completed,
            r?r->time:"Nessuno scatto",r?r->hash:"-",r?r->first_hash:"-",r?r->build:"",r?r->controls:"");
        lv_obj_t *scroll=ui_panel(body,0,54,976,314,UI_PAPER); lv_obj_add_flag(scroll,LV_OBJ_FLAG_SCROLLABLE);
        v->camera_scroll=scroll;
        ui_text(scroll,info,0,0,950,&radio_font_18,UI_INK); return;
    }
    if(v->page==PAGE_PHOTO) {
        if(index>=0) picture(v,body,CAM_MAX,v->camera->pixels.full,CAM_WIDTH,CAM_HEIGHT,0,0,v->camera_zoom?256:192);
        int x=660;
        button(body,"Camera",x,0,300,BACK_CAMERA); button(body,"Galleria",x,54,300,GALLERY);
        button(body,v->camera_zoom?"Adatta":"Scala 1:1",x,108,300,ZOOM);
        button(body,"Precedente",x,162,145,PREVIOUS); button(body,"Successiva",x+155,162,145,NEXT);
        button(body,"Dettagli",x,216,300,DETAILS);
        button(body,"Elimina",x,270,300,REMOVE);
        if(v->camera_delete_confirm) {
            ui_text(body,"Eliminare questa foto?",x,328,300,&radio_font_18,UI_INK);
            button(body,"Si",x,360,145,YES); button(body,"Annulla",x+155,360,145,NO);
        }
        return;
    }
    uint32_t now=lv_tick_get();
    bool show_photo=index>=0 && now<v->camera_photo_until;
    if(show_photo || (index>=0 && s->state!=CAM_PREVIEW && !v->camera->preview_number))
        picture(v,body,CAM_MAX,v->camera->pixels.full,CAM_WIDTH,CAM_HEIGHT,0,0,192);
    else if(v->camera->preview_number && (s->state==CAM_PREVIEW || busy))
        picture(v,body,CAM_MAX+1,v->camera->pixels.preview,CAM_PREVIEW_W,CAM_PREVIEW_H,0,0,384);
    else ui_text(body,"Avvio anteprima",50,120,410,&radio_font_28,UI_MUTED);
    if(now<v->camera_flash_until) {
        lv_obj_t *flash=ui_panel(body,0,0,480,360,0xffffff);
        lv_obj_set_style_bg_opa(flash,190,0);
        lv_obj_remove_flag(flash,LV_OBJ_FLAG_CLICKABLE);
    }
    int x=505;
    ui_text(body,v->camera_request?"Attesa arresto audio e scansione FM":s->message,x,0,470,&radio_font_18,UI_INK);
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
