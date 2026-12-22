#include "src/ui/widgets/station_carousel.h"
#include "src/ui/theme/theme.h"

static const lv_image_dsc_t *star_image(void)
{
    enum { SIDE=24 };
    static const uint32_t rows[SIDE]={
        0x000000,0x001000,0x001000,0x003800,0x003800,0x007c00,
        0x007c00,0x00fe00,0xfffffe,0x7ffffc,0x3ffff8,0x0fffe0,
        0x07ffc0,0x03ff80,0x03ff80,0x03ff80,0x07ffc0,0x07ffc0,
        0x07efc0,0x0783c0,0x0f01e0,0x0c0060,0x080020,0x000000,
    };
    static uint8_t mask[SIDE*SIDE];
    static const lv_image_dsc_t image={
        .header={.magic=LV_IMAGE_HEADER_MAGIC,.cf=LV_COLOR_FORMAT_A8,
            .w=SIDE,.h=SIDE,.stride=SIDE},
        .data_size=sizeof(mask),.data=mask
    };
    static bool ready;
    if(!ready) {
        for(unsigned y=0;y<SIDE;++y)
            for(unsigned x=0;x<SIDE;++x)
                mask[y*SIDE+x]=(rows[y]&(UINT32_C(1)<<x))?LV_OPA_COVER:LV_OPA_TRANSP;
        ready=true;
    }
    return &image;
}

static void card_click(lv_event_t *event)
{
    station_card_t *card=lv_event_get_user_data(event);
    station_carousel_t *row=card->carousel;
    if(!row->count || lv_obj_has_flag(card->body,LV_OBJ_FLAG_HIDDEN)) return;
    row->port.activate(row->port.context,card->index,card->khz,
        lv_event_get_target_obj(event)==card->star);
}

static void card_art(station_card_t *card,const station_card_model_t *item)
{
    if(!item->art || !item->art_width || !item->art_height) {
        lv_obj_add_flag(card->logo,LV_OBJ_FLAG_HIDDEN);
        lv_obj_remove_flag(card->icon,LV_OBJ_FLAG_HIDDEN);
        return;
    }
    if(card->image.data!=item->art) {
        lv_image_cache_drop(&card->image);
        card->image=(lv_image_dsc_t){.header={.magic=LV_IMAGE_HEADER_MAGIC,
            .cf=LV_COLOR_FORMAT_RAW_ALPHA,.w=item->art_width,.h=item->art_height},
            .data_size=(uint32_t)item->art_size,.data=item->art};
        lv_image_set_src(card->logo,&card->image);
        lv_image_set_scale(card->logo,256*80/
            (item->art_width>item->art_height?item->art_width:item->art_height));
    }
    lv_obj_remove_flag(card->logo,LV_OBJ_FLAG_HIDDEN);
    lv_obj_add_flag(card->icon,LV_OBJ_FLAG_HIDDEN);
}

static void carousel_fill(station_carousel_t *row)
{
    int32_t scroll=lv_obj_get_scroll_x(row->track);
    row->scroll=scroll>0?scroll:0;
    unsigned first=(unsigned)row->scroll/STATION_CARD_STEP;
    for(unsigned i=0;i<STATION_CARD_SLOTS;++i) {
        station_card_t *card=&row->cards[i];
        unsigned position=first+i;
        if(position>=row->count) {
            lv_obj_add_flag(card->body,LV_OBJ_FLAG_HIDDEN);
            continue;
        }
        station_card_model_t item=row->port.item(row->port.context,position);
        card->index=item.index;
        card->khz=item.frequency;
        card->favorite=item.favorite;
        lv_obj_set_x(card->body,(int32_t)position*STATION_CARD_STEP);
        lv_obj_remove_flag(card->body,LV_OBJ_FLAG_HIDDEN);
        lv_obj_set_style_bg_color(card->body,lv_color_hex(item.playing?UI_ACCENT:UI_SURFACE),0);
        lv_obj_set_style_border_color(card->body,lv_color_hex(item.focused?UI_FOCUS:UI_LINE),0);
        lv_obj_set_style_border_width(card->body,item.focused?2:1,0);
        lv_label_set_text(card->name,item.name);
        if(item.frequency)
            lv_label_set_text_fmt(card->frequency,"%u,%02u MHz",item.frequency/1000,(item.frequency%1000)/10);
        else lv_label_set_text(card->frequency,"");
        lv_obj_set_style_image_recolor(card->star_icon,
            lv_color_hex(item.favorite?0xb67c0b:0x817b74),0);
        if(item.favorite_locked) lv_obj_add_state(card->star,LV_STATE_DISABLED);
        else lv_obj_remove_state(card->star,LV_STATE_DISABLED);
        card_art(card,&item);
    }
}

static void carousel_scroll(lv_event_t *event)
{
    carousel_fill(lv_event_get_user_data(event));
}

void station_carousel_create(station_carousel_t *row,lv_obj_t *body,unsigned count,int32_t scroll,
                             const char *icon,station_carousel_port_t port)
{
    row->count=count;
    row->port=port;
    row->track=ui_panel(body,0,104,976,166,UI_PAPER);
    lv_obj_add_flag(row->track,LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_scroll_dir(row->track,LV_DIR_HOR);
    lv_obj_set_scrollbar_mode(row->track,LV_SCROLLBAR_MODE_AUTO);
    lv_obj_t *extent=ui_panel(row->track,(int32_t)row->count*STATION_CARD_STEP-9,0,1,1,UI_PAPER);
    lv_obj_remove_flag(extent,LV_OBJ_FLAG_CLICKABLE);
    for(unsigned i=0;i<STATION_CARD_SLOTS;++i) {
        station_card_t *card=&row->cards[i];
        *card=(station_card_t){.carousel=row};
        card->body=ui_button(row->track,"",0,2,STATION_CARD_STEP-10,150,false,NULL,0);
        lv_obj_add_event_cb(card->body,card_click,LV_EVENT_CLICKED,card);
        card->icon=ui_text(card->body,icon,
            14,61,80,LV_FONT_DEFAULT,UI_FOCUS);
        lv_obj_set_style_text_align(card->icon,LV_TEXT_ALIGN_CENTER,0);
        lv_obj_set_style_transform_pivot_x(card->icon,40,0);
        lv_obj_set_style_transform_pivot_y(card->icon,10,0);
        lv_obj_set_style_transform_scale(card->icon,384,0);
        card->logo=lv_image_create(card->body);
        lv_obj_set_pos(card->logo,14,34);
        lv_image_set_pivot(card->logo,0,0);
        lv_obj_remove_flag(card->logo,LV_OBJ_FLAG_CLICKABLE);
        card->name=ui_text(card->body,"",110,42,138,&radio_font_21,UI_INK);
        lv_obj_set_height(card->name,58);
        lv_label_set_long_mode(card->name,LV_LABEL_LONG_DOT);
        card->frequency=ui_text(card->body,"",110,108,155,&radio_font_18,UI_MUTED);
        card->star=ui_button(card->body,"",236,8,44,44,false,NULL,0);
        card->star_icon=lv_image_create(card->star);
        lv_image_set_src(card->star_icon,star_image());
        lv_obj_center(card->star_icon);
        lv_obj_remove_flag(card->star_icon,LV_OBJ_FLAG_CLICKABLE);
        lv_obj_add_event_cb(card->star,card_click,LV_EVENT_CLICKED,card);
    }
    lv_obj_update_layout(row->track);
    lv_obj_scroll_to_x(row->track,scroll,LV_ANIM_OFF);
    carousel_fill(row);
    lv_obj_add_event_cb(row->track,carousel_scroll,LV_EVENT_SCROLL,row);
}

void station_carousel_focus(station_carousel_t *row,unsigned position)
{
    lv_obj_scroll_to_x(row->track,(int32_t)position*STATION_CARD_STEP,LV_ANIM_OFF);
    carousel_fill(row);
}

void station_carousel_invalidate_art(station_carousel_t *row)
{
    if(!row->track) return;
    for(unsigned i=0;i<STATION_CARD_SLOTS;++i) {
        station_card_t *card=&row->cards[i];
        lv_obj_add_flag(card->logo,LV_OBJ_FLAG_HIDDEN);
        lv_obj_remove_flag(card->icon,LV_OBJ_FLAG_HIDDEN);
        lv_image_cache_drop(&card->image);
        card->image.data=NULL;
    }
}

void station_carousel_invalidate_items(station_carousel_t *row)
{
    row->count=0;
    row->scroll=0;
    if(row->track) {
        lv_obj_add_flag(row->track,LV_OBJ_FLAG_HIDDEN);
        lv_obj_remove_flag(row->track,LV_OBJ_FLAG_SCROLLABLE);
    }
}

void station_carousel_detach(station_carousel_t *row)
{
    station_carousel_invalidate_art(row);
    row->track=NULL;
    row->count=0;
}
