#ifndef RADIO_EQ_SETTINGS_H
#define RADIO_EQ_SETTINGS_H
#include "core/equalizer.h"
void eq_settings_publish(eq_preferences_t preferences);
eq_preferences_t eq_settings_snapshot(void);
#endif
