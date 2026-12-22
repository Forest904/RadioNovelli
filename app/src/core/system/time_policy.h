#ifndef RADIO_TIME_POLICY_H
#define RADIO_TIME_POLICY_H
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

typedef struct { uint64_t next_ms; unsigned failures; } time_auto_t;
typedef struct {
    char os[32], local[40], rtc[32], source[64], validity[96], error[128];
    bool rtc_available, trusted, display_valid, rtc_validity_known, rtc_data_invalid;
    unsigned rtc_voltage_flags;
} time_status_t;

bool time_auto_due(time_auto_t *,uint64_t now_ms,bool online,int network_state);
bool time_parse_utc(const char *input,long long *epoch);
bool time_parse_italy(const char *input,long long *epoch);
int time_last_sunday(int year,int month);
#endif
