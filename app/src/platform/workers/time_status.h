#ifndef RADIO_TIME_STATUS_H
#define RADIO_TIME_STATUS_H
#include "src/core/system/time_policy.h"
void time_status_read(time_status_t *status);
void time_display_clock(char out[6]);
bool time_set_manual(const char *input, time_status_t *status);
bool time_set_local(const char *input, time_status_t *status);
void time_set_timezone(unsigned zone); /* 0 Europe/Rome, 1 UTC */
unsigned time_get_timezone(void);
bool time_manual_ready(void);
void time_manual_attested(bool success);
bool time_network_start(void);
/* 0 idle, 1 running, 2 succeeded (pending HTTPS marker), -1 failed. */
int time_network_state(void);
void time_network_finished(bool attested);
#endif
