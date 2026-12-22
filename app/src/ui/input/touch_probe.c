#include "src/ui/input/touch_probe.h"
#include "src/ui/theme/theme.h"
#include <stdio.h>

static void target(lv_event_t *event)
{
    touch_probe_t *p=lv_obj_get_user_data(lv_obj_get_screen(lv_event_get_target_obj(event)));
    p->report("target",(int)(intptr_t)lv_event_get_user_data(event));
}
static void scrolled(lv_event_t *event)
{
    touch_probe_t *p=lv_event_get_user_data(event);
    p->report("scroll_y",lv_obj_get_scroll_y(p->list));
}
void touch_probe_init(touch_probe_t *p, touch_probe_report_t report)
{
    p->screen=lv_screen_active();
    p->report=report;
    lv_obj_set_user_data(p->screen,p);
    lv_obj_set_style_bg_color(p->screen,lv_color_hex(UI_PAPER),0);
    lv_obj_remove_flag(p->screen,LV_OBJ_FLAG_SCROLLABLE);
    const char *corners[]={"1 Alto SX","2 Alto DX","3 Basso SX","4 Basso DX"};
    for(int i=0;i<4;++i)
        ui_button(p->screen,corners[i],i%2?824:24,i/2?512:24,176,64,false,target,i+1);
    ui_text(p->screen,"Prova touch U05",280,24,464,&radio_font_28,UI_INK);
    ui_text(p->screen,"Tocca i 4 angoli, poi scorri la lista.",240,70,560,&radio_font_21,UI_MUTED);
    p->list=ui_panel(p->screen,24,128,976,352,UI_SURFACE);
    lv_obj_add_flag(p->list,LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_scroll_dir(p->list,LV_DIR_VER);
    lv_obj_set_scrollbar_mode(p->list,LV_SCROLLBAR_MODE_ON);
    lv_obj_add_event_cb(p->list,scrolled,LV_EVENT_SCROLL_END,p);
    for(int i=0;i<12;++i) {
        char text[64];
        snprintf(text,sizeof(text),"Riga %d di 12",i+1);
        ui_button(p->list,text,16,12+i*72,920,60,false,target,100+i+1);
    }
    ui_text(p->screen,"Solo display e touch",300,530,424,&radio_font_18,UI_MUTED);
    lv_obj_update_layout(p->screen);
}
void touch_probe_destroy(touch_probe_t *p)
{
    lv_obj_clean(p->screen);
    lv_obj_set_user_data(p->screen,NULL);
}
