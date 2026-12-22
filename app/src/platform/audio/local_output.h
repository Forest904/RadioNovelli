#ifndef RADIO_LOCAL_OUTPUT_H
#define RADIO_LOCAL_OUTPUT_H
#include "src/core/audio/equalizer.h"
#include "src/core/player/media_snapshots.h"
#include "src/platform/linux/board_port.h"

typedef bool (*output_pin_fn)(board_control_t,unsigned);
static inline bool output_relays(output_endpoint_t output,output_pin_fn pin)
{
    bool external=output==OUTPUT_EXTERNAL;
    return pin(BOARD_SPEAKER_L,external) && pin(BOARD_SPEAKER_R,external);
}
static inline unsigned output_state_for(output_endpoint_t output)
{
    if(output==OUTPUT_JACK) return AUDIO_OUTPUT_JACK;
    if(output==OUTPUT_EXTERNAL) return AUDIO_OUTPUT_EXTERNAL;
    return AUDIO_OUTPUT_INTERNAL;
}
static inline eq_output_t output_curve(output_endpoint_t output)
{
    if(output==OUTPUT_JACK) return EQ_WIRED;
    if(output==OUTPUT_BLUETOOTH) return EQ_BLUETOOTH;
    return EQ_INTERNAL;
}
#endif
