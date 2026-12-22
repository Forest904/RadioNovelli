#ifndef RADIO_PCM_EQUALIZER_H
#define RADIO_PCM_EQUALIZER_H
#include "src/core/audio/equalizer.h"
#include <stdbool.h>
typedef struct pcm_equalizer pcm_equalizer_t;
/* The playback worker owns the filter history for one continuous stereo stream. */
/* Fixed upstream scaling. Unknown PCM, tuner and video get no credit. */
typedef enum { PCM_UNSCALED, PCM_HALF, PCM_QUARTER } pcm_level_t;
bool pcm_equalizer_input(pcm_equalizer_t **,unsigned rate,pcm_level_t,eq_curve_t,
                         void *samples,unsigned frames);
bool pcm_equalizer_process(pcm_equalizer_t **, unsigned rate, eq_curve_t,
                           void *samples, unsigned frames);
bool pcm_equalizer_settled(const pcm_equalizer_t *,eq_curve_t);
void pcm_equalizer_close(pcm_equalizer_t **);
#endif
