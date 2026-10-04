#ifndef RADIO_FM_RDS_H
#define RADIO_FM_RDS_H
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
typedef struct {
    unsigned frequency;
    uint16_t pi;
    char name[97], text[385];
    bool valid;
} fm_rds_t;
/* Publish only a complete observation bracketed by the same frequency/PI.
 * All input strings are T4B UTF-16BE, including their trailing terminator. */
bool fm_rds_observe(fm_rds_t *out, unsigned expected, unsigned before,
    unsigned after, uint16_t pi_before, uint16_t pi_after,
    const uint8_t *name, size_t name_size, const uint8_t *text, size_t text_size);
#endif
