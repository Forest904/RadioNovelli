#ifndef RADIO_UI_FORM_H
#define RADIO_UI_FORM_H
#include "src/core/system/form.h"
#include "lvgl.h"
/* Value is borrowed only during callback; consumers must copy if needed. */
typedef void (*ui_form_result_t)(void *context, const char *value);
typedef struct {
    lv_obj_t *root, *field, *error;
    form_t model;
    ui_form_result_t result;
    void *context;
} ui_form_t;
void ui_form_open(ui_form_t *form, form_kind_t kind, const char *title,
                  ui_form_result_t result, void *context);
void ui_form_close(ui_form_t *form);
#endif
