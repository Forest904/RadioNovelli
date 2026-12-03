#ifndef RADIO_LINUX_DISPLAY_H
#define RADIO_LINUX_DISPLAY_H
#include "lvgl.h"
#include <stddef.h>
typedef struct {
    int fd;
    unsigned stride;
    size_t bytes;
    unsigned char *mapped, *saved, *draw;
    lv_display_t *display;
    bool measure_flush;
    uint64_t copied_bytes, copy_ns;
} linux_display_t;
/* Accept only the validated 1024x600 RGB565 mode; never change it. */
bool linux_display_open(linux_display_t *state, const char *path);
bool linux_display_close(linux_display_t *state);
#endif
