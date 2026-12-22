#ifndef RADIO_FM_SEQUENCE_H
#define RADIO_FM_SEQUENCE_H
#include <stdbool.h>
#include <stdint.h>
typedef enum {
    FM_SAFE_AUDIO, FM_TUNER_OFF, FM_RESET_LOW, FM_RESET_HIGH, FM_POWER_ON,
    FM_SYSTEM_RESET, FM_READY, FM_VERSION, FM_DAB_STEREO, FM_TUNER_VOLUME,
    FM_DAB_DATABASE, FM_TUNE, FM_CHECK_TUNE, FM_SEARCH, FM_CHECK_SEARCH, FM_ROUTE, FM_VOLUME, FM_AMP_POWER,
    FM_AMP_FAULT_RELEASE, FM_UNMUTE, FM_STOP_TUNER
} fm_operation_t;
typedef enum { FM_OP_PENDING, FM_OP_DONE, FM_OP_FAILED } fm_operation_result_t;
typedef enum { FM_SEQUENCE_IDLE, FM_SEQUENCE_STARTING, FM_SEQUENCE_PLAYING,
               FM_SEQUENCE_STOPPING, FM_SEQUENCE_STOPPED, FM_SEQUENCE_ERROR,
               FM_SEQUENCE_FAULT } fm_sequence_status_t;
typedef struct {
    void *context;
    /* Both callbacks must return promptly; first=true starts one operation. */
    fm_operation_result_t (*operation)(void *,fm_operation_t,bool first,uint32_t now);
    void (*cancel)(void *);
} fm_sequence_port_t;
typedef struct {
    fm_sequence_port_t port;
    fm_sequence_status_t status;
    unsigned step;
    uint32_t since;
    bool entered, waiting, start_failed, cleanup_failed;
} fm_sequence_t;
void fm_sequence_init(fm_sequence_t *sequence,fm_sequence_port_t port);
bool fm_sequence_start(fm_sequence_t *sequence);
void fm_sequence_restart_route(fm_sequence_t *sequence);
void fm_sequence_stop(fm_sequence_t *sequence);
void fm_sequence_poll(fm_sequence_t *sequence,uint32_t now);
#endif
