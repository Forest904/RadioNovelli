#ifndef RADIO_EQ_SETTINGS_H
#define RADIO_EQ_SETTINGS_H
#include "src/core/audio/equalizer.h"
void output_sensed_jack(int inserted);
void output_manual_jack(int enabled);
output_endpoint_t output_requested(int bluetooth);
void eq_settings_publish(eq_preferences_t preferences);
eq_preferences_t eq_settings_snapshot(void);
eq_state_t eq_settings_state(void);
eq_curve_t eq_settings_request(eq_output_t profile,uint64_t *revision);
void eq_settings_report(uint64_t revision,eq_state_t state);
#endif
