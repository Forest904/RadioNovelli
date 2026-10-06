#ifndef RADIO_LINUX_TOUCH_H
#define RADIO_LINUX_TOUCH_H
#include "lvgl.h"
typedef struct {
    int fd, x, y;
    bool pressed, dropped, failed;
    unsigned reports, presses, releases, resyncs;
    lv_indev_t *input;
    void (*activity)(void *context);
    void *activity_context;
    bool consume_until_release;
} linux_touch_t;
/* Uses kernel single-pointer emulation, observed on the validated ft5x06. */
bool linux_touch_open(linux_touch_t *state, const char *path, lv_display_t *display);
void linux_touch_close(linux_touch_t *state);
#endif
