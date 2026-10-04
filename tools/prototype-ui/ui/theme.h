#ifndef RADIO_THEME_H
#define RADIO_THEME_H
#include "lvgl.h"
LV_FONT_DECLARE(radio_font_18);
LV_FONT_DECLARE(radio_font_21);
LV_FONT_DECLARE(radio_font_28);
enum { UI_PAPER=0xfaf6ef, UI_SURFACE=0xfffcf7, UI_ACCENT=0xf2d4bc,
       UI_INK=0x35312d, UI_MUTED=0x6f675e, UI_LINE=0xd9d0c4, UI_FOCUS=0x805334 };
lv_obj_t *ui_panel(lv_obj_t *parent, int x, int y, int w, int h, uint32_t color);
lv_obj_t *ui_text(lv_obj_t *parent, const char *text, int x, int y, int width,
                  const lv_font_t *font, uint32_t color);
lv_obj_t *ui_button(lv_obj_t *parent, const char *text, int x, int y, int w, int h,
                    bool selected, lv_event_cb_t callback, intptr_t action);
#endif
