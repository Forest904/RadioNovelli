#include "platform/tuner_pcm.h"
#include "platform/eq_settings.h"
#include "platform/local_output.h"
#include "platform/bt_output.h"
#include "services/music_clip.h"
#include <tinyalsa/asoundlib.h>
#include <errno.h>
#include <stdio.h>
#include <string.h>
#include <stdatomic.h>
#include <time.h>

static atomic_bool active;
static atomic_uint applied_output;
static output_endpoint_t desired_output(int unused)
{
    char address[18];
    (void)unused;
    return output_requested(bt_output_target(address));
}
static bool output_volume(fm_mixer_t *m,output_endpoint_t endpoint,unsigned volume,bool muted)
{
    if(endpoint==OUTPUT_BLUETOOTH) return fm_mixer_route(m,false);
    return fm_mixer_local_volume(m,endpoint,volume,muted);
}
unsigned tuner_output_state(void) { return atomic_load(&applied_output); }
bool tuner_pcm_active(void) { return atomic_load(&active); }

static uint64_t milliseconds(void)
{
    struct timespec now;
    clock_gettime(CLOCK_MONOTONIC,&now);
    return (uint64_t)now.tv_sec*1000+(unsigned long)now.tv_nsec/1000000;
}

static struct pcm_config tuner_config(void)
{
    return (struct pcm_config){.channels=2,.rate=48000,.period_size=1024,.period_count=4,
        .format=PCM_FORMAT_S16_LE,.start_threshold=1024,.stop_threshold=4096,.avail_min=1024};
}

static bool close_analog_capture(tuner_pcm_t *stream)
{
    if(!stream->capture) return true;
    bool ok=pcm_close(stream->capture)==0;
    stream->capture=NULL;
    return fm_mixer_capture(&stream->owner->mixer,false) && ok;
}

static bool release(void *context,fm_mixer_t *mixer)
{
    tuner_pcm_t *stream=context;
    atomic_store(&applied_output,AUDIO_OUTPUT_NONE);
    bool ok=true;
    if(bt_output_owned(&stream->bt) && !bt_output_close(&stream->bt)) ok=false;
    if(stream->jack && !fm_mixer_headphones(mixer,false,false)) ok=false;
    stream->jack=false;
    if(!stream->configured) {
        stream->clip_failed=false;
        return close_analog_capture(stream) && ok;
    }
    if(!fm_mixer_pcm(mixer,false)) ok=false;
    if(stream->playback && pcm_close(stream->playback)) ok=false;
    if(stream->capture && pcm_close(stream->capture)) ok=false;
    pcm_equalizer_close(&stream->filter);
    atomic_store(&active,false);
    *stream=(tuner_pcm_t){.owner=stream->owner,.bt=stream->bt};
    return ok;
}

static eq_output_t output_profile(output_endpoint_t endpoint)
{
    return endpoint==OUTPUT_BLUETOOTH?EQ_BLUETOOTH:endpoint==OUTPUT_JACK?EQ_WIRED:EQ_INTERNAL;
}

static bool route_needed(void *context)
{
    tuner_pcm_t *stream=context;
    if(stream->configured) return false;
    const eq_curve_t flat={0};
    eq_curve_t curve=eq_settings_snapshot().curve[output_profile(stream->owner->endpoint)];
    return memcmp(&curve,&flat,sizeof(curve))!=0;
}

static bool route(void *context,fm_mixer_t *mixer)
{
    tuner_pcm_t *stream=context;
    const eq_curve_t flat={0};
    if(bt_output_owned(&stream->bt)) return false;
    stream->jack=stream->owner->endpoint==OUTPUT_JACK;
    stream->bluetooth=stream->owner->endpoint==OUTPUT_BLUETOOTH;
    eq_curve_t curve=eq_settings_snapshot().curve[output_profile(stream->owner->endpoint)];
    if(!stream->bluetooth && !memcmp(&curve,&flat,sizeof(curve))) return stream->jack?fm_mixer_headphones(mixer,true,true):fm_mixer_route(mixer,true);
    struct pcm_config config=tuner_config();
    stream->configured=true;
    stream->capture=pcm_open(0,0,PCM_IN|PCM_NONBLOCK|PCM_NORESTART,&config);
    if(!stream->bluetooth) stream->playback=pcm_open(0,0,PCM_OUT|PCM_NONBLOCK|PCM_NORESTART,&config);
    if(!stream->capture || !pcm_is_ready(stream->capture) ||
       (!stream->bluetooth && (!stream->playback || !pcm_is_ready(stream->playback)))) return false;
    if(stream->bluetooth) {
        char address[18];
        if(!bt_output_target(address) || !bt_output_open(&stream->bt,address,48000)) return false;
    }
    /* hw_params may change bias. Read back both direct switches off before DAC on. */
    if(!fm_mixer_route(mixer,false) || !fm_mixer_pcm(mixer,true)) return false;
    if(stream->jack && (!fm_mixer_route(mixer,false) || !fm_mixer_headphones(mixer,true,false))) return false;
    stream->last_write_ms=milliseconds();
    fprintf(stderr,"TUNER_PCM route=%s rate=48000 direct=off\n",stream->bluetooth?"INB-ADC-BT":"INB-ADC-DAC");
    return true;
}

static bool analog_clip_step(tuner_pcm_t *stream,radio_source_t source)
{
    if(!music_clip_waiting(source) || stream->owner->sequence.status!=FM_SEQUENCE_PLAYING) {
        stream->clip_failed=false;
        return close_analog_capture(stream);
    }
    if(stream->clip_failed) return true;
    if(!stream->capture) {
        struct pcm_config config=tuner_config();
        stream->capture=pcm_open(0,0,PCM_IN|PCM_NONBLOCK|PCM_NORESTART,&config);
        if(!stream->capture || !pcm_is_ready(stream->capture) ||
           !fm_mixer_capture(&stream->owner->mixer,true)) goto failed;
    }
    int frames=pcm_readi(stream->capture,stream->samples,1024);
    if(frames>0 && frames<=1024) music_clip_feed(source,stream->samples,(unsigned)frames,48000);
    else if(frames>1024 || (frames<0 && errno!=EAGAIN && errno!=EINTR)) goto failed;
    return true;
failed:
    stream->clip_failed=true;
    fprintf(stderr,"TUNER_CLIP_CAPTURE_FAILED source=%u\n",source);
    return close_analog_capture(stream);
}

static bool step(void *context)
{
    tuner_pcm_t *stream=context;
    if(stream->owner->sequence.status==FM_SEQUENCE_PLAYING && !stream->owner->rerouting)
        atomic_store(&applied_output,output_state_for(stream->owner->endpoint));
    else atomic_store(&applied_output,AUDIO_OUTPUT_NONE);
    radio_source_t source=stream->owner->dab_mode?RADIO_DAB:RADIO_FM;
    if(!stream->configured) return analog_clip_step(stream,source);
    if(milliseconds()-stream->last_write_ms>750) return false;
    if(!stream->pending) {
        int frames=pcm_readi(stream->capture,stream->samples,1024);
        if(frames<0) return errno==EAGAIN || errno==EINTR;
        if(!frames) return true;
        if(frames>1024) return false;
        if(stream->owner->sequence.status==FM_SEQUENCE_PLAYING)
            music_clip_feed(source,stream->samples,(unsigned)frames,48000);
        if(!pcm_equalizer_process(&stream->filter,48000,
            eq_settings_snapshot().curve[output_profile(stream->owner->endpoint)],stream->samples,(unsigned)frames)) return false;
        stream->offset=0;
        stream->pending=(unsigned)frames;
    }
    int frames=stream->bluetooth?
        bt_output_write(&stream->bt,stream->samples+2*stream->offset,stream->pending,
                        stream->owner->volume,stream->owner->muted):
        pcm_writei(stream->playback,stream->samples+2*stream->offset,stream->pending);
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
    stream->bt.fd=-1;
    fm->desired_output=desired_output;
    fm->output_volume=output_volume;
    fm->pcm_context=stream;
    fm->pcm_route=route;
    fm->pcm_step=step;
    fm->pcm_route_needed=route_needed;
    fm->pcm_close=release;
}
