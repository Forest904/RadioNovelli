#ifndef RADIO_SYSTEM_CONTRACT_H
#define RADIO_SYSTEM_CONTRACT_H
#include <stdbool.h>
#include <stdint.h>
#define SYSTEM_CONTRACT_VERSION 1
typedef enum { SYS_DIM, SYS_STANDBY, SYS_SUSPEND, SYS_HALT, SYS_POWEROFF } system_power_t;
typedef struct { bool implemented, observed, qualified; } system_capability_t;
typedef struct {
    unsigned version;
    system_capability_t dim,standby,halt,suspend,poweroff,backlight_off;
    system_capability_t telemetry,rtc_retention,t4b_pcm;
} system_snapshot_t;
system_snapshot_t system_snapshot_initial(void);
/* Qualification is evidence attached to a release/profile, not a probe result. */
bool system_capability_usable(system_capability_t capability);
typedef enum { SAMPLE_ABSENT, SAMPLE_IO_ERROR, SAMPLE_UNCALIBRATED, SAMPLE_VALID } sample_validity_t;
typedef enum { ENERGY_INA_BUS_UV, ENERGY_LTC_VOLTAGE_UV, ENERGY_LTC_CURRENT_UA } energy_channel_t;
typedef struct {
    energy_channel_t channel;
    uint16_t raw;
    int64_t value;
    uint64_t mono_ms;
    sample_validity_t validity;
    uint32_t calibration_id;
    unsigned bus,address,reg;
} energy_sample_t;
typedef struct { uint32_t id; int32_t sense_milliohm; bool qualified; } energy_calibration_t;
energy_sample_t energy_convert(energy_channel_t,uint16_t,uint64_t,const energy_calibration_t *);
bool energy_fresh(const energy_sample_t *,uint64_t now,uint64_t maximum_age);
typedef struct {
    bool enabled;
    uint32_t calibration_id;
    int64_t low_uv, recovery_uv;
    uint64_t maximum_age_ms, dwell_ms;
} battery_policy_t;
typedef struct { bool pending, latched; uint64_t since_ms; } battery_guard_t;
/* Returns a one-shot intent. Caller must use the ordinary supervised shutdown. */
bool battery_shutdown_due(battery_guard_t *,const battery_policy_t *,const energy_sample_t *,uint64_t);
#endif
