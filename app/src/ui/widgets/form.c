#include "src/ui/widgets/form.h"
#include "src/ui/theme/theme.h"

void ui_form_close(ui_form_t *f)
{
    if(f->root) {
        lv_textarea_set_text(f->field, "");
        lv_obj_delete(f->root);
    }
    f->root=f->field=f->error=NULL;
    form_cancel(&f->model);
    f->result=NULL;
    f->context=NULL;
}
static void action(lv_event_t *event)
{
    ui_form_t *f=lv_event_get_user_data(event);
    lv_event_code_t code=lv_event_get_code(event);
    if(code==LV_EVENT_CANCEL) { ui_form_close(f); return; }
    if(code!=LV_EVENT_READY && code!=LV_EVENT_CLICKED) return;
    form_error_t error=FORM_TOO_LONG;
    if(form_set(&f->model,lv_textarea_get_text(f->field)))
        error=form_validate(f->model.kind,f->model.draft);
    if(error!=FORM_VALID) {
        lv_label_set_text(f->error,form_error_text(error));
        return;
    }
    if(f->result) f->result(f->context,f->model.draft);
    ui_form_close(f);
}
static void reveal(lv_event_t *event)
{
    ui_form_t *f=lv_event_get_user_data(event);
    /* Hold to reveal; releasing or dragging away masks immediately. */
    lv_textarea_set_password_mode(f->field,lv_event_get_code(event)!=LV_EVENT_PRESSED);
}
static void cancel(lv_event_t *event)
{
    ui_form_close(lv_event_get_user_data(event));
}
void ui_form_open(ui_form_t *f, form_kind_t kind, const char *title,
                  ui_form_result_t result, void *context)
{
    ui_form_close(f);
    if(!form_open(&f->model,kind,"")) return;
    f->result=result; f->context=context;
    f->root=ui_panel(lv_layer_top(),0,0,1024,600,UI_PAPER);
    lv_obj_add_flag(f->root,LV_OBJ_FLAG_CLICKABLE);
    ui_text(f->root,title,24,16,700,&radio_font_28,UI_INK);
    lv_obj_t *back=ui_button(f->root,"Annulla",820,10,180,48,false,NULL,0);
    lv_obj_add_event_cb(back,cancel,LV_EVENT_CLICKED,f);
    lv_obj_t *save=ui_button(f->root,"Salva",640,10,160,48,false,NULL,0);
    lv_obj_add_event_cb(save,action,LV_EVENT_CLICKED,f);
    f->field=lv_textarea_create(f->root);
    lv_obj_set_pos(f->field,24,76); lv_obj_set_size(f->field,760,64);
    lv_obj_set_style_text_font(f->field,&radio_font_21,0);
    lv_obj_set_style_bg_color(f->field,lv_color_hex(UI_SURFACE),0);
    lv_obj_set_style_bg_opa(f->field,LV_OPA_COVER,0);
    lv_obj_set_style_border_width(f->field,1,0);
    lv_obj_set_style_pad_all(f->field,12,0);
    lv_textarea_set_one_line(f->field,true);
    if(kind==FORM_DATETIME) lv_textarea_set_placeholder_text(f->field,"Es.: 2026-10-07 00:39 (Italia)");
    lv_textarea_set_max_length(f->field,(uint32_t)form_limit(kind));
    lv_textarea_set_password_show_time(f->field,0);
    lv_textarea_set_password_mode(f->field,(kind==FORM_PASSWORD || kind==FORM_PIN));
    if((kind==FORM_PASSWORD || kind==FORM_PIN)) {
        lv_obj_t *show=ui_button(f->root,"Tieni: mostra",804,76,196,64,false,NULL,0);
        lv_obj_add_event_cb(show,reveal,LV_EVENT_PRESSED,f);
        lv_obj_add_event_cb(show,reveal,LV_EVENT_RELEASED,f);
        lv_obj_add_event_cb(show,reveal,LV_EVENT_PRESS_LOST,f);
    }
    f->error=ui_text(f->root,"",24,154,970,&radio_font_18,UI_INK);
    lv_obj_t *keyboard=lv_keyboard_create(f->root);
    lv_obj_set_align(keyboard,LV_ALIGN_TOP_LEFT);
    lv_obj_set_pos(keyboard,16,208); lv_obj_set_size(keyboard,992,376);
    static lv_font_t keyboard_font;
    keyboard_font=radio_font_21;
    keyboard_font.fallback=LV_FONT_DEFAULT;
    lv_obj_set_style_text_font(keyboard,&keyboard_font,LV_PART_ITEMS);
    lv_obj_set_style_text_color(keyboard,lv_color_hex(UI_INK),LV_PART_ITEMS);
    lv_obj_set_style_text_color(keyboard,lv_color_hex(UI_INK),LV_PART_ITEMS|LV_STATE_CHECKED);
    lv_obj_set_style_text_color(keyboard,lv_color_hex(UI_INK),LV_PART_ITEMS|LV_STATE_PRESSED);
    lv_obj_set_style_bg_color(keyboard,lv_color_hex(UI_ACCENT),LV_PART_ITEMS|LV_STATE_CHECKED);
    lv_obj_set_style_bg_color(keyboard,lv_color_hex(UI_ACCENT),LV_PART_ITEMS|LV_STATE_PRESSED);
    lv_obj_set_style_bg_color(keyboard,lv_color_hex(UI_SURFACE),LV_PART_ITEMS);
    lv_obj_set_style_bg_opa(keyboard,LV_OPA_COVER,LV_PART_ITEMS);
    lv_obj_set_style_border_width(keyboard,1,LV_PART_ITEMS);
    lv_obj_set_style_border_color(keyboard,lv_color_hex(UI_LINE),LV_PART_ITEMS);
    lv_obj_set_style_pad_all(keyboard,6,0);
    lv_keyboard_set_textarea(keyboard,f->field);
    lv_obj_add_event_cb(keyboard,action,LV_EVENT_READY,f);
    lv_obj_add_event_cb(keyboard,action,LV_EVENT_CANCEL,f);
}
