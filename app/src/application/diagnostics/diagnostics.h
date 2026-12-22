#ifndef RADIO_APPLICATION_DIAGNOSTICS_H
#define RADIO_APPLICATION_DIAGNOSTICS_H
#include <stdint.h>
#include <stdio.h>
#include "src/core/resources/resources.h"

enum { RADIO_DIAGNOSTIC_CAPACITY = 1024 };
typedef enum {
    RADIO_DIAG_ACCEPTED, RADIO_DIAG_STARTED, RADIO_DIAG_COMPLETED,
    RADIO_DIAG_FAILED, RADIO_DIAG_COMMITTED, RADIO_DIAG_RELEASED,
    RADIO_DIAG_UNCERTAIN, RADIO_DIAG_TIMEOUT,
    RADIO_DIAG_LEASE_GRANTED, RADIO_DIAG_RELEASE_REQUESTED
} radio_diag_phase_t;
typedef struct {
    uint64_t monotonic_ms, operation, generation;
    uint32_t service, phase, outcome;
} radio_diag_event_t;
typedef struct {
    radio_diag_event_t events[RADIO_DIAGNOSTIC_CAPACITY];
    unsigned count;
    uint64_t dropped;
} radio_diagnostics_t;

/* Single-owner sink. Export only after the owner stops recording and from a
 * non-UI thread; no storage work occurs in the operation path. */
void radio_diag_record(radio_diagnostics_t *,uint32_t service,
                       radio_diag_phase_t phase,uint32_t outcome,
                       uint64_t operation,uint64_t generation);
int radio_diag_export(const radio_diagnostics_t *,FILE *);
void radio_diag_attach_resources(resource_arbiter_t *,radio_diagnostics_t *);
#endif
