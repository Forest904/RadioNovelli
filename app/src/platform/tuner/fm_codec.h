#ifndef RADIO_FM_CODEC_H
#define RADIO_FM_CODEC_H
#include <stdbool.h>
/* Configure the qualified PCM format without starting playback; amp must be safe. */
bool fm_codec_initialize(void);
#endif
