#ifndef RADIO_BROWSER_AUDIO_H
#define RADIO_BROWSER_AUDIO_H
#include "src/core/player/player.h"
#include "src/platform/audio/web_linux.h"
#include "components/browser/pcm_fifo.h"
typedef struct {
    audio_port_t legacy;
    web_linux_t pcm;
    uint32_t request;
    bool selected, stopping, reported;
    browser_pcm_path_t path;
} browser_audio_t;
audio_port_t browser_audio_port(browser_audio_t *,audio_port_t);
void browser_audio_controls(browser_audio_t *,unsigned,bool,unsigned);
#endif
