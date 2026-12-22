#ifndef RADIO_PREFERENCES_H
#define RADIO_PREFERENCES_H
#include "src/core/audio/equalizer.h"
/* U27 v1 stores fixed width values. No pointers or native struct layout on disk. */
typedef struct {
    unsigned volume, brightness, timeout_seconds, timezone;
    unsigned last_fm_khz, page, radio_tab, music_tab, focus_fm;
    eq_preferences_t eq;
} radio_preferences_t;
#endif
