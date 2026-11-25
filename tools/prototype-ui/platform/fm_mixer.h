#ifndef RADIO_FM_MIXER_H
#define RADIO_FM_MIXER_H
#include <stdbool.h>
struct mixer;
typedef struct { struct mixer *handle; } fm_mixer_t;
bool fm_mixer_open(fm_mixer_t *mixer);
void fm_mixer_close(fm_mixer_t *mixer);
/* Call only while amplifier is muted. Every write is read back. */
bool fm_mixer_route(fm_mixer_t *mixer,bool enabled);
bool fm_mixer_pcm(fm_mixer_t *,bool enable);
/* Normalized UI level maps to the qualified raw range 0..16. */
bool fm_mixer_volume(fm_mixer_t *mixer,unsigned percent,bool muted);
#endif
