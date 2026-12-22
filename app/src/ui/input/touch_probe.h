#ifndef RADIO_TOUCH_PROBE_H
#define RADIO_TOUCH_PROBE_H
#include "lvgl.h"
typedef void (*touch_probe_report_t)(const char *event, int value);
typedef struct {
    lv_obj_t *screen, *list;
    touch_probe_report_t report;
} touch_probe_t;
void touch_probe_init(touch_probe_t *probe, touch_probe_report_t report);
void touch_probe_destroy(touch_probe_t *probe);
#endif
