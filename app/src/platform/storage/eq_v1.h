#ifndef RADIO_EQ_V1_H
#define RADIO_EQ_V1_H
#include "src/core/audio/equalizer.h"
#include <stdbool.h>

/* Experimental v1 writers used ±8. Only accept that extension on input. */
static inline bool eq_v1_decode(int gain,int8_t *out)
{
    if(gain < -8 || gain > 8) return false;
    *out=gain < -EQ_GAIN_LIMIT_DB ? -EQ_GAIN_LIMIT_DB :
         gain > EQ_GAIN_LIMIT_DB ? EQ_GAIN_LIMIT_DB : gain;
    return true;
}
#endif
