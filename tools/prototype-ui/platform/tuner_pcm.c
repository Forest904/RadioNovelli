#include "platform/tuner_pcm.h"
#include "platform/eq_settings.h"
#include "platform/local_output.h"
#include <tinyalsa/asoundlib.h>
#include <errno.h>
#include <stdio.h>
#include <string.h>
#include <stdatomic.h>
#include <time.h>

static atomic_bool active;
static atomic_uint applied_output;
unsigned tuner_output_state(void) { return atomic_load(&applied_output); }
bool tuner_pcm_active(void) { return atomic_load(&active); }

static uint64_t milliseconds(void)
{
    struct timespec now;
    clock_gettime(CLOCK_MONOTONIC,&now);
    return (uint64_t)now.tv_sec*1000+(unsigned long)now.tv_nsec/1000000;
}

static bool release(void *context,fm_mixer_t *mixer)
{
    tuner_pcm_t *stream=context;
    atomic_store(&applied_output,AUDIO_OUTPUT_NONE);
    bool ok=true;
    if(stream->jack && !fm_mixer_headphones(mixer,false,false)) ok=false;
    stream->jack=false;
    if(!stream->configured) return ok;
    if(!fm_mixer_pcm(mixer,false)) ok=false;
    if(stream->playback && pcm_close(stream->playback)) ok=false;
    if(stream->capture && pcm_close(stream->capture)) ok=false;
    pcm_equalizer_close(&stream->filter);
    atomic_store(&active,false);
    *stream=(tuner_pcm_t){.owner=stream->owner};
    return ok;
}

static bool route(void *context,fm_mixer_t *mixer)
{
    tuner_pcm_t *stream=context;
    const eq_curve_t flat={0};
    stream->jack=stream->owner->endpoint==OUTPUT_JACK;
    eq_curve_t curve=eq_settings_snapshot().curve[stream->jack?EQ_WIRED:EQ_INTERNAL];
    if(!memcmp(&curve,&flat,sizeof(curve))) return stream->jack?fm_mixer_headphones(mixer,true,true):fm_mixer_route(mixer,true);
    struct pcm_config config={.channels=2,.rate=48000,.period_size=1024,.period_count=4,
        .format=PCM_FORMAT_S16_LE,.start_threshold=1024,.stop_threshold=4096,.avail_min=1024};
    stream->configured=true;
    stream->capture=pcm_open(0,0,PCM_IN|PCM_NONBLOCK|PCM_NORESTART,&config);
    stream->playback=pcm_open(0,0,PCM_OUT|PCM_NONBLOCK|PCM_NORESTART,&config);
    if(!stream->capture || !pcm_is_ready(stream->capture) ||
       !stream->playback || !pcm_is_ready(stream->playback)) return false;
    /* hw_params may change bias. Read back both direct switches off before DAC on. */
    if(!fm_mixer_route(mixer,false) || !fm_mixer_pcm(mixer,true)) return false;
    if(stream->jack && (!fm_mixer_route(mixer,false) || !fm_mixer_headphones(mixer,true,false))) return false;
    stream->last_write_ms=milliseconds();
    fprintf(stderr,"TUNER_PCM route=INB-ADC-DAC rate=48000 direct=off\n");
    return true;
}

static bool step(void *context)
{
    tuner_pcm_t *stream=context;
    if(stream->owner->sequence.status==FM_SEQUENCE_PLAYING && !stream->owner->rerouting)
        atomic_store(&applied_output,output_state_for(stream->owner->endpoint));
    else atomic_store(&applied_output,AUDIO_OUTPUT_NONE);
    if(!stream->configured) return true;
    if(milliseconds()-stream->last_write_ms>750) return false;
    if(!stream->pending) {
        int frames=pcm_readi(stream->capture,stream->samples,1024);
        if(frames<0) return errno==EAGAIN || errno==EINTR;
        if(!frames) return true;
        if(frames>1024 || !pcm_equalizer_process(&stream->filter,48000,
            eq_settings_snapshot().curve[stream->jack?EQ_WIRED:EQ_INTERNAL],stream->samples,(unsigned)frames)) return false;
        stream->offset=0;
        stream->pending=(unsigned)frames;
    }
    int frames=pcm_writei(stream->playback,stream->samples+2*stream->offset,stream->pending);
    if(frames<0) return errno==EAGAIN || errno==EINTR;
    if((unsigned)frames>stream->pending) return false;
    if(frames) { stream->last_write_ms=milliseconds(); atomic_store(&active,true); }
    stream->offset+=(unsigned)frames;
    stream->pending-=(unsigned)frames;
    return true;
}

void tuner_pcm_bind(tuner_pcm_t *stream,fm_linux_t *fm)
{
    stream->owner=fm;
    fm->desired_output=output_requested;
    fm->output_volume=fm_mixer_local_volume;
    fm->pcm_context=stream;
    fm->pcm_route=route;
    fm->pcm_step=step;
    fm->pcm_close=release;
}
