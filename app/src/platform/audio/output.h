#ifndef RADIO_SESSION_OUTPUT_H
#define RADIO_SESSION_OUTPUT_H
#include "src/platform/audio/session.h"
#include "src/platform/audio/web_pcm.h"

/* A partially initialized local device still requires cleanup. Amplifier
 * sequencing and cancellation remain with the board-specific adapter. */
static inline bool audio_local_open(bool *owned,unsigned rate,output_endpoint_t route,
                                    output_pin_fn pin)
{
    *owned=true;
    return web_pcm_open(rate) && output_relays(route,pin) && web_pcm_route(route);
}

/* The hardware mixer already attenuates local PCM. Only Bluetooth needs
 * software volume here. Never process a partially written block twice. */
static inline int audio_output_write(audio_session_t *session,bool bluetooth,
                                     const int16_t *samples,unsigned frames,
                                     unsigned volume,bool muted)
{
    return bluetooth ? bt_output_write(&session->output,samples,frames,volume,muted)
                     : web_pcm_write(samples,frames);
}
#endif
