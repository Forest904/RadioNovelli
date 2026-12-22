#ifndef RADIO_AUDIO_SESSION_H
#define RADIO_AUDIO_SESSION_H
#include "src/platform/audio/bt_output.h"
#include "src/platform/audio/local_output.h"
#include "src/platform/audio/eq_settings.h"
#include "src/services/media/pcm_equalizer.h"
#include "src/core/system/error.h"
#include <string.h>

/* Worker-owned. The player arbitrates the board lease. The Bluetooth
 * adapter arbitrates the process generation. A filter may span several
 * writes, but must be reset at every discontinuity. */
typedef struct {
    bt_output_t output;
    pcm_equalizer_t *filter;
    uint64_t eq_revision;
    radio_error_t error;
} audio_session_t;
#define AUDIO_SESSION_INIT { .output={.fd=-1} }

static inline bool audio_route_changed(const audio_session_t *s,
    output_endpoint_t current,output_endpoint_t next,const char *address)
{
    return next!=current ||
        (s->output.fd>=0 && (!address || strcmp(s->output.address,address)));
}
static inline bool audio_session_open_bt(audio_session_t *s,const char *address,unsigned rate)
{
    if(bt_output_owned(&s->output)) return false;
    bool ok=bt_output_open(&s->output,address,rate);
    s->error=radio_error(RADIO_OUTPUT,ok?RADIO_OK:RADIO_UNAVAILABLE,0,0);
    return ok;
}
static inline bool audio_session_close_bt(audio_session_t *s)
{
    bool ok=!bt_output_owned(&s->output) || bt_output_close(&s->output);
    s->error=radio_error(RADIO_OUTPUT,ok?RADIO_OK:RADIO_RELEASE_UNCERTAIN,0,0);
    return ok;
}
static inline bool audio_pipeline_process(audio_session_t *s,unsigned rate,
    pcm_level_t level,output_endpoint_t endpoint,void *samples,unsigned frames)
{
    eq_curve_t curve=eq_settings_request(output_curve(endpoint),&s->eq_revision);
    bool ok=pcm_equalizer_input(&s->filter,rate,level,curve,samples,frames);
    eq_settings_report(s->eq_revision,!ok?EQ_FAILED:
        pcm_equalizer_settled(s->filter,curve)?EQ_RUNNING:EQ_WAITING);
    return ok;
}
static inline void audio_pipeline_reset(audio_session_t *s)
{
    eq_settings_report(s->eq_revision,EQ_WAITING);
    pcm_equalizer_close(&s->filter);
    s->eq_revision=0;
}
#endif
