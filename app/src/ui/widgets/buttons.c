#include "src/ui/screens/internal.h"

void screen_btn(lv_obj_t *parent, const char *text, int x, int y, int w, int h, bool active, intptr_t action)
{
    ui_button(parent, text, x, y, w, h, active, screen_on_action, action);
}

lv_obj_t *screen_state_button(lv_obj_t *parent,const char *text,int x,int y,int w,int h,bool selected,intptr_t action)
{
    lv_obj_t *button=ui_button(parent,text,x,y,w,h,selected,screen_on_action,action);
    lv_obj_set_style_opa(button,LV_OPA_40,LV_STATE_DISABLED);
    return button;
}
