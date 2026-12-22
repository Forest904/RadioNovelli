#ifndef RADIO_WEB_PCM_H
#define RADIO_WEB_PCM_H
#include <stdbool.h>
#include <stdint.h>
#include "src/core/audio/equalizer.h"
/* Worker-only sink. No LVGL calls. PCM writes must be nonblocking. */
bool web_pcm_open(unsigned rate);
bool web_pcm_route(output_endpoint_t output);
bool web_pcm_volume(unsigned volume,bool muted);
int web_pcm_write(const int16_t *pcm,unsigned frames);
bool web_pcm_reset(void);
bool web_pcm_close(void);
#endif
