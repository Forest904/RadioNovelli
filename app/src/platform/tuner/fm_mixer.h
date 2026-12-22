#ifndef RADIO_FM_MIXER_H
#define RADIO_FM_MIXER_H
#include <stdbool.h>
#include "src/core/audio/equalizer.h"
struct mixer;
typedef struct { struct mixer *handle; } fm_mixer_t;
bool fm_mixer_open(fm_mixer_t *mixer);
void fm_mixer_close(fm_mixer_t *mixer);
/* Call only while amplifier is muted. Every write is read back. */
bool fm_mixer_route(fm_mixer_t *mixer,bool enabled);
bool fm_mixer_capture(fm_mixer_t *,bool enable);
bool fm_mixer_pcm(fm_mixer_t *,bool enable);
bool fm_mixer_headphones(fm_mixer_t *,bool enable,bool analog);
bool fm_mixer_local_volume(fm_mixer_t *,output_endpoint_t,unsigned percent,bool muted);
/* Internal-speaker wrapper for tuner runners without an endpoint callback. */
bool fm_mixer_volume(fm_mixer_t *mixer,unsigned percent,bool muted);
#endif
