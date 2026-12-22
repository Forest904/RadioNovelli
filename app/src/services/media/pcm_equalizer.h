#ifndef RADIO_PCM_EQUALIZER_H
#define RADIO_PCM_EQUALIZER_H
#include "src/core/audio/equalizer.h"
#include <stdbool.h>
typedef struct pcm_equalizer pcm_equalizer_t;
/* The playback worker owns the filter history for one continuous stereo stream. */
bool pcm_equalizer_process(pcm_equalizer_t **, unsigned rate, eq_curve_t,
                           void *samples, unsigned frames);
void pcm_equalizer_close(pcm_equalizer_t **);
#endif
