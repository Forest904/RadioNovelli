#ifndef RADIO_BACKLIGHT_H
#define RADIO_BACKLIGHT_H
#include <stdbool.h>
typedef struct { char path[256]; unsigned maximum, requested, observed; bool valid; } backlight_t;
/* Sysfs readback confirms the programmed level, never physical darkness. */
bool backlight_open(backlight_t *, const char *pattern);
bool backlight_set(backlight_t *, unsigned percent);
#endif
