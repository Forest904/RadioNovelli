#ifndef RADIO_TUNER_PCM_H
#define RADIO_TUNER_PCM_H
#include "src/platform/tuner/fm_linux.h"
#include "src/services/media/pcm_equalizer.h"
#include "src/platform/audio/session.h"
typedef struct {
    struct pcm *capture,*playback;
    audio_session_t session;
    unsigned offset,pending;
    int16_t samples[2048];
    bool configured,jack,bluetooth,clip_failed;
    fm_linux_t *owner;
    uint64_t last_write_ms;
} tuner_pcm_t;
bool tuner_pcm_active(void);
unsigned tuner_output_state(void);
void tuner_pcm_bind(tuner_pcm_t *,fm_linux_t *);
#endif
