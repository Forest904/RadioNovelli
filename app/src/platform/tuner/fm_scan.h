#ifndef RADIO_FM_SCAN_H
#define RADIO_FM_SCAN_H
#include <pthread.h>
#include <stdatomic.h>
#include <stdbool.h>
#include <stdint.h>
#include "src/services/radio/dab_identity.h"

enum { FM_SCAN_CAPACITY=411 };
typedef struct {
    pthread_t thread;
    atomic_bool cancel,done;
    atomic_uint count;
    unsigned frequencies[FM_SCAN_CAPACITY];
    char names[FM_SCAN_CAPACITY][96];
    uint16_t pi[FM_SCAN_CAPACITY];
    unsigned mode; /* 0 FM survey, 1 DAB DB enumeration, 2 explicit DAB RF rebuild. */
    uint64_t trace_token,trace_generation;
    uint8_t dab_info[DAB_SERVICES_MAX][DAB_INFO_SIZE];
    char ensembles[DAB_SERVICES_MAX][64];
    unsigned cursor;
    bool running;
    atomic_bool complete,failed,released;
} fm_scan_t;
void fm_scan_init(fm_scan_t *scan);
bool fm_scan_start(fm_scan_t *scan);
void fm_scan_cancel(fm_scan_t *scan);
void fm_scan_poll(fm_scan_t *scan);
void fm_scan_reset(fm_scan_t *scan);
#endif
