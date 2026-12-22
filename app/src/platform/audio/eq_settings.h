#ifndef RADIO_EQ_SETTINGS_H
#define RADIO_EQ_SETTINGS_H
#include "src/core/audio/equalizer.h"
void output_sensed_jack(int inserted);
void output_manual_jack(int enabled);
output_endpoint_t output_requested(int bluetooth);
void eq_settings_publish(eq_preferences_t preferences);
eq_preferences_t eq_settings_snapshot(void);
#endif
