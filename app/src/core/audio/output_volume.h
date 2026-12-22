#ifndef RADIO_OUTPUT_VOLUME_H
#define RADIO_OUTPUT_VOLUME_H
#include <stdbool.h>
static inline bool output_silent(unsigned percent,bool muted)
{
    return muted || percent==0;
}
#endif
