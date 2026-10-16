#ifndef RADIO_TIME_STATUS_H
#define RADIO_TIME_STATUS_H
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
typedef struct { uint64_t next_ms; unsigned failures; } time_auto_t;
/* Monotonic scheduler: link availability permits a probe; only NTP proves time. */
bool time_auto_due(time_auto_t *,uint64_t now_ms,bool online,int network_state);
typedef struct {
    char os[32], local[40], rtc[32], source[64], validity[96], error[128];
    bool rtc_available, trusted;
} time_status_t;
bool time_parse_utc(const char *input, long long *epoch);
bool time_parse_italy(const char *input, long long *epoch);
void time_status_read(time_status_t *status);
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
