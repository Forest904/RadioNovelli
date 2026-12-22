#include "src/ui/widgets/carousel.h"
#include "src/ui/theme/theme.h"

enum { CARD_WIDTH=312, CARD_STEP=332, SIDE=332 };
static void select_card(lv_event_t *event)
{
    carousel_t *c=lv_event_get_user_data(event);
    unsigned index=(unsigned)lv_obj_get_index(lv_event_get_target_obj(event));
    if(index<c->rendered_count && c->action) c->action(c->context,index,true);
}
static void scrolled(lv_event_t *event)
{
    carousel_t *c=lv_event_get_user_data(event);
    if(c->positioning || !c->rendered_count) return;
    int32_t x=lv_obj_get_scroll_x(c->track);
    unsigned index=x<=0?0:(unsigned)(x+CARD_STEP/2)/CARD_STEP;
    if(index>=c->rendered_count) index=c->rendered_count-1;
    if(index!=c->focus) {
        c->focus=index;
        for(unsigned i=0;i<c->rendered_count;++i) {
            lv_obj_t *card=lv_obj_get_child(c->track,(int32_t)i);
            lv_obj_set_style_bg_color(card,lv_color_hex(i==index?UI_ACCENT:UI_SURFACE),0);
        }
        if(c->action) c->action(c->context,index,false);
    }
}
void carousel_focus(carousel_t *c,unsigned index)
{
    if(!c->rendered_count) return;
    if(index>=c->rendered_count) index=c->rendered_count-1;
    c->positioning=true;
    c->focus=index;
    lv_obj_scroll_to_x(c->track,(int32_t)index*CARD_STEP,LV_ANIM_OFF);
    for(unsigned i=0;i<c->rendered_count;++i)
        lv_obj_set_style_bg_color(lv_obj_get_child(c->track,(int32_t)i),
                                 lv_color_hex(i==index?UI_ACCENT:UI_SURFACE),0);
    c->positioning=false;
}
void carousel_create(carousel_t *c,lv_obj_t *parent,const radio_collection_t *collection,
                     unsigned focus,int playing,const char *playing_name,const char *quality,const char *unknown_quality,
                     carousel_action_t action,void *context)
{
    *c=(carousel_t){.collection=collection,.rendered_count=collection->count,
                    .action=action,.context=context};
    c->track=ui_panel(parent,0,68,976,204,UI_PAPER);
    lv_obj_add_flag(c->track,LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_scroll_dir(c->track,LV_DIR_HOR);
    lv_obj_set_scroll_snap_x(c->track,LV_SCROLL_SNAP_CENTER);
    lv_obj_set_scrollbar_mode(c->track,LV_SCROLLBAR_MODE_OFF);
    lv_obj_set_style_pad_right(c->track,SIDE,0);
    for(unsigned i=0;i<collection->count;++i) {
        const radio_item_t *item=&collection->items[i];
        lv_obj_t *card=ui_button(c->track,"",SIDE+(int)i*CARD_STEP,8,CARD_WIDTH,180,
                                 i==focus,NULL,0);
        lv_obj_clean(card);
        const char *name=(int)i==playing && playing_name?playing_name:item->title;
        lv_obj_t *title=ui_text(card,name?name:"Stazione",16,22,280,
                                &radio_font_21,UI_INK);
        lv_label_set_long_mode(title,LV_LABEL_LONG_SCROLL_CIRCULAR);
        lv_obj_set_height(title,30);
        lv_obj_t *detail=ui_text(card,item->detail?item->detail:"",16,70,280,
                                 &radio_font_18,UI_MUTED);
        lv_label_set_long_mode(detail,LV_LABEL_LONG_SCROLL_CIRCULAR);
        lv_obj_set_height(detail,26);
        ui_text(card,(int)i==playing && quality?quality:unknown_quality?unknown_quality:"",16,100,280,
                &radio_font_18,UI_MUTED);
        ui_text(card,(int)i==playing?"In ascolto":"Tocca per ascoltare",16,126,280,
                &radio_font_18,UI_INK);
        lv_obj_add_flag(card,LV_OBJ_FLAG_SNAPPABLE);
        lv_obj_add_event_cb(card,select_card,LV_EVENT_CLICKED,c);
    }
    if(!collection->count)
        ui_text(c->track,"Elenco stazioni vuoto",100,80,776,&radio_font_21,UI_MUTED);
    lv_obj_update_layout(c->track);
    carousel_focus(c,focus);
    lv_obj_add_event_cb(c->track,scrolled,LV_EVENT_SCROLL_END,c);
}
