#ifndef RADIO_LINUX_AUDIO_H
#define RADIO_LINUX_AUDIO_H
#include "core/player.h"
#include "platform/fm_linux.h"
#include "services/mock_audio.h"
typedef struct {
    fm_linux_t fm;
    mock_audio_t mock;
    audio_port_t mock_port;
    bool real_fm, stopping, pending;
    uint32_t request;
    audio_result_t result;
} linux_audio_t;
audio_port_t linux_audio_port(linux_audio_t *audio);
bool linux_audio_controls(linux_audio_t *audio,unsigned volume,bool muted);
#endif
