#ifndef RADIO_FM_RDS_H
#define RADIO_FM_RDS_H
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
extern const uint8_t fm_program_name_request[5];
typedef struct {
    unsigned frequency;
    uint16_t pi;
    uint32_t sample_generation; /* Zero for a decoded value not sampled by live polling. */
    char name[97], text[385];
    bool valid;
} fm_rds_t;
/* Native tuner values. Strength is NOT SNR; quality has no calibrated scale. */
typedef struct {
    unsigned identity, strength, quality;
    bool dab, strength_valid, quality_valid;
} radio_reception_t;
bool t4b_text_decode(char *out,size_t capacity,const uint8_t *data,size_t size);
/* Publish a station name bracketed by the same frequency/PI; text is optional.
 * All input strings are T4B UTF-16BE, including their trailing terminator. */
bool fm_rds_observe(fm_rds_t *out, unsigned expected, unsigned before,
    unsigned after, uint16_t pi_before, uint16_t pi_after,
    const uint8_t *name, size_t name_size, const uint8_t *text, size_t text_size);
#endif
