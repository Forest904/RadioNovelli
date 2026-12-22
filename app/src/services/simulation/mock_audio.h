#ifndef RADIO_MOCK_AUDIO_H
#define RADIO_MOCK_AUDIO_H
#include "src/core/player/player.h"
typedef struct {
    bool pending, fail_next;
    uint32_t due, request;
    unsigned starts, stops;
    unsigned fm_frequency;
    bool releasing, release_clock_set, fail_release;
    uint32_t release_delay, release_since;
} mock_audio_t;
audio_port_t mock_audio_port(mock_audio_t *mock);
#endif
