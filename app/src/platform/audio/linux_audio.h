#ifndef RADIO_LINUX_AUDIO_H
#define RADIO_LINUX_AUDIO_H
#include "src/core/player/player.h"
#include "src/platform/tuner/fm_linux.h"
#include "src/platform/tuner/fm_scan.h"
#include "src/services/simulation/mock_audio.h"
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
    bool dab_verified_catalog;
    uint8_t dab_info[DAB_SERVICES_MAX][DAB_INFO_SIZE];
    char dab_names[DAB_SERVICES_MAX][96],dab_ensembles[DAB_SERVICES_MAX][64];
    radio_source_t active_source;
} linux_audio_t;
audio_port_t linux_audio_port(linux_audio_t *audio);
bool linux_audio_controls(linux_audio_t *audio,unsigned volume,bool muted);
void linux_audio_set_scan(linux_audio_t *audio,fm_scan_t *scan);
void linux_audio_set_dab_count(linux_audio_t *audio,unsigned count);
/* Publish only while player lease is released, before submitting any new start. */
void linux_audio_set_dab_catalog(linux_audio_t *audio,unsigned count,
    const uint8_t info[][DAB_INFO_SIZE],const char names[][96],const char ensembles[][64]);
#endif
