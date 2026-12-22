#include "src/platform/audio/session.h"
#include "src/core/audio/presets.h"
#include "src/services/media/pcm_equalizer.h"
#include "src/platform/audio/eq_settings.h"
#include <assert.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>

static void transitions(unsigned rate)
{
    pcm_equalizer_t *eq=NULL;
    int16_t block[4096]={0};
    unsigned duration=rate*30/1000;
    eq_curve_t flat={{0}},bass=eq_factory(EQ_BASS)->curve;
    assert(pcm_equalizer_process(&eq,rate,flat,block,512));
    for(unsigned i=0;i<duration;i++) block[2*i]=15000;
    assert(pcm_equalizer_process(&eq,rate,bass,block,duration-1));
    assert(!pcm_equalizer_settled(eq,bass));
    for(unsigned i=1;i<duration-1;i++) {
        assert(abs(block[2*i]-block[2*i-2])<100);
        assert(!block[2*i+1]);
    }
    assert(pcm_equalizer_process(&eq,rate,bass,block,1));
    assert(pcm_equalizer_settled(eq,bass));
    for(unsigned k=0;k<1000;k++) {
        unsigned len=k%3?127:1536;
        memset(block,0,sizeof(block));
        eq_curve_t curve=eq_factory(k%EQ_CUSTOM)->curve;
        assert(pcm_equalizer_process(&eq,rate,curve,block,len));
        for(unsigned j=0;j<len;j++) assert(!block[2*j+1]);
    }
    for(unsigned i=0;i<2;i++) assert(pcm_equalizer_process(&eq,rate,flat,block,2048));
    assert(pcm_equalizer_settled(eq,flat));
    for(unsigned i=0;i<4096;i++) block[i]=(int16_t)(i*97);
    int16_t copy[4096];
    memcpy(copy,block,sizeof(block));
    assert(pcm_equalizer_process(&eq,rate,flat,block,2048));
    assert(!memcmp(copy,block,sizeof(block)));
    pcm_equalizer_close(&eq);
}

static void signals(unsigned rate,unsigned id,pcm_level_t level)
{
    pcm_equalizer_t *eq=NULL;
    eq_curve_t curve=eq_factory(id)->curve;
    unsigned seed=1;
    double pink[12]={0};
    unsigned clipped=0;
    for(unsigned block=0;block<100;block++) {
        int16_t data[1024]={0};
        for(unsigned i=0;i<512;i++) {
            unsigned n=512*block+i;
            double t=6.283185307179586*n/rate;
            /* Voss pink noise and a multitone on separate channels. */
            if(block<70) {
                unsigned k=0;
                while(k<11 && !((n+1)&(1u<<k))) k++;
                seed=1664525u*seed+1013904223u;
                pink[k]=((seed>>16)-32768.)/32;
                for(unsigned j=0;j<12;j++) data[2*i]+=(int16_t)pink[j];
                data[2*i+1]=(int16_t)(4000*(sin(80*t)+sin(1000*t)+sin(10000*t)));
            } else if(block==80 && !i) data[2*i]=16000;
            else if(block==95) data[2*i]=(i/32)%2?32767:-32768;
        }
        for(unsigned i=0;i<1024;i++) data[i]/=(1<<level);
        assert(pcm_equalizer_input(&eq,rate,level,curve,data,512));
        for(unsigned i=0;i<1024;i++) {
            if(block<95) assert(abs((int)data[i])<32767);
            if(block==94) assert(data[i]==0);
            if(block>=95 && abs((int)data[i])>=32767) clipped++;
        }
    }
    printf("rate=%u preset=%u level=%u full_scale_rail_samples=%u\n",rate,id,(unsigned)level,clipped);
    if(level!=PCM_UNSCALED) assert(!clipped);
    pcm_equalizer_close(&eq);
}

static void routes(unsigned rate)
{
    audio_session_t session=AUDIO_SESSION_INIT;
    eq_preferences_t pref={.route=3};
    pref.curve[EQ_INTERNAL]=eq_factory(EQ_BASS)->curve;
    pref.curve[EQ_WIRED]=eq_factory(EQ_SPEECH)->curve;
    pref.curve[EQ_BLUETOOTH]=eq_factory(EQ_ROCK)->curve;
    eq_settings_publish(pref);
    for(unsigned i=OUTPUT_INTERNAL;i<=OUTPUT_BLUETOOTH;i++) {
        eq_curve_t target=pref.curve[i==OUTPUT_JACK?EQ_WIRED:i==OUTPUT_BLUETOOTH?EQ_BLUETOOTH:EQ_INTERNAL];
        pcm_equalizer_t *ref=NULL;
        int16_t samples[2048]={16000},expected[2048]={16000};
        assert(pcm_equalizer_process(&ref,rate,target,expected,1024));
        assert(audio_pipeline_process(&session,rate,PCM_UNSCALED,(output_endpoint_t)i,samples,1024));
        assert(!memcmp(expected,samples,sizeof(samples)));
        assert(eq_settings_state()==EQ_RUNNING);
        pcm_equalizer_close(&ref);
        audio_pipeline_reset(&session);
        assert(eq_settings_state()==EQ_WAITING);
    }
    int16_t pair[2]={0};
    assert(!audio_pipeline_process(&session,0,PCM_UNSCALED,OUTPUT_INTERNAL,pair,1));
    assert(eq_settings_state()==EQ_FAILED);
}

int main(void)
{
    uint64_t old;
    eq_preferences_t pref={.route=3};
    eq_settings_request(EQ_INTERNAL,&old);
    eq_settings_publish(pref);
    eq_settings_report(old,EQ_RUNNING);
    assert(eq_settings_state()==EQ_WAITING);
    assert(!eq_factory(EQ_CUSTOM));
    for(unsigned rate=44100;rate<=48000;rate+=3900) {
        routes(rate);
        transitions(rate);
        for(unsigned id=0;id<EQ_CUSTOM;id++)
            for(unsigned level=PCM_UNSCALED;level<=PCM_QUARTER;level++)
                signals(rate,id,(pcm_level_t)level);
    }
}
