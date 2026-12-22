#include "components/microphone/microphone.h"
bool mic_hardware(bool playback,unsigned source,unsigned boost,unsigned filter,
    int16_t *samples,unsigned frames,atomic_bool *cancel,atomic_uint *volume,
    mic_progress_fn progress,void *context,bool *safe)
{
    (void)playback; (void)source; (void)boost; (void)filter; (void)samples; (void)frames;
    (void)cancel; (void)volume; (void)progress; (void)context; *safe=true;
    return false; /* PC UI never silently invents microphone samples. */
}
