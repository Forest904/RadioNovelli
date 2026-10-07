#ifndef RADIO_LINUX_AUDIO_H
#define RADIO_LINUX_AUDIO_H
#include "core/player.h"
#include "platform/fm_linux.h"
#include "platform/fm_scan.h"
#include "services/mock_audio.h"
typedef struct {
    fm_linux_t fm;
    mock_audio_t mock;
    audio_port_t mock_port;
    bool real_fm, stopping, pending;
    bool deferred;
    unsigned deferred_frequency;
    int deferred_direction;
    fm_scan_t *scan;
    uint32_t request;
    audio_result_t result;
    unsigned dab_count;
    radio_source_t active_source;
} linux_audio_t;
audio_port_t linux_audio_port(linux_audio_t *audio);
bool linux_audio_controls(linux_audio_t *audio,unsigned volume,bool muted);
void linux_audio_set_scan(linux_audio_t *audio,fm_scan_t *scan);
void linux_audio_set_dab_count(linux_audio_t *audio,unsigned count);
#endif
