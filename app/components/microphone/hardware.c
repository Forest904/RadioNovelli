#define _POSIX_C_SOURCE 200809L
#include "components/microphone/microphone.h"
#include "src/platform/linux/board_port.h"
#include "src/platform/tuner/fm_mixer.h"
#include <tinyalsa/asoundlib.h>
#include <errno.h>
#include <glob.h>
#include <math.h>
#include <stdio.h>
#include <string.h>
#include <time.h>
static uint64_t ms(void)
{ struct timespec t; clock_gettime(CLOCK_MONOTONIC,&t); return (uint64_t)t.tv_sec*1000+t.tv_nsec/1000000; }
static void pause_ms(unsigned n)
{ struct timespec t={n/1000,(long)(n%1000)*1000000}; nanosleep(&t,NULL); }
static bool delay(unsigned n,atomic_bool *cancel)
{ uint64_t until=ms()+n; while(ms()<until) { if(atomic_load(cancel)) return false; pause_ms(5); } return true; }
static bool gpio(board_control_t pin,unsigned v)
{
    if(!board_request(pin,v)) return false;
    for(unsigned n=0;n<100;n++) { unsigned actual; if(board_read(pin,&actual) && actual==v) return true; pause_ms(5); }
    return false;
}
static bool safe_gpio(void)
{
    bool ok=gpio(BOARD_AMP_UNMUTE,0);
    if(!gpio(BOARD_AMP_FAULT,1)) ok=false;
    if(!gpio(BOARD_AMP_POWER,0)) ok=false;
    if(!gpio(BOARD_SPEAKER_L,0)) ok=false;
    if(!gpio(BOARD_SPEAKER_R,0)) ok=false;
    return ok;
}
static bool preflight(void)
{
    const board_control_t pins[]={BOARD_AMP_POWER,BOARD_AMP_UNMUTE,BOARD_AMP_FAULT,BOARD_TUNER_ENABLE,BOARD_TUNER_POWER,BOARD_TUNER_RESET};
    const unsigned values[]={0,0,1,0,0,1};
    for(unsigned i=0;i<6;i++) { unsigned v; if(!board_read(pins[i],&v) || v!=values[i]) return false; }
    FILE *f=fopen("/proc/sys/kernel/tainted","r"); unsigned value=1;
    if(f) { if(fscanf(f,"%u",&value)!=1) value=1; fclose(f); }
    return value==0;
}
static bool set(struct mixer *m,const char *name,int value)
{
    struct mixer_ctl *c=mixer_get_ctl_by_name(m,name); if(!c) { fprintf(stderr,"MIC_MISSING_CONTROL %s\n",name); return false; }
    unsigned n=mixer_ctl_get_num_values(c); if(!n || n>2) return false;
    bool ok=true;
    for(unsigned i=0;i<n;i++) if(mixer_ctl_set_value(c,i,value)) ok=false;
    for(unsigned i=0;i<n;i++) if(mixer_ctl_get_value(c,i)!=value) ok=false;
    if(!ok) fprintf(stderr,"MIC_CONTROL_FAILED %s=%d\n",name,value);
    return ok;
}
static bool routes_off(struct mixer *m)
{
    bool ok=true; char name[96];
    const char *sides[]={"Left","Right"},*mixers[]={"ADC","HP","SPK","REC"};
    const char *inputs[]={"MIC1","MIC2","INA1","INA2","INB1","INB2","Left DAC","Right DAC"};
    for(unsigned side=0;side<2;side++) for(unsigned mix=0;mix<4;mix++)
        for(unsigned input=0;input<(mix?8U:6U);input++) {
            snprintf(name,sizeof(name),"%s %s Mixer %s Switch",sides[side],mixers[mix],inputs[input]);
            if(!set(m,name,0)) ok=false;
        }
    const char *zero[]={"Speaker Volume","Speaker Switch","Headphone Volume","Headphone Switch","Receiver Volume","Receiver Switch"};
    for(unsigned i=0;i<6;i++) if(!set(m,zero[i],0)) ok=false;
    return ok;
}
static bool registers(const char *phase,bool analog_required)
{
    glob_t g={0}; bool found=false,analog=false,clean=true,bypass_off=false,agc_off=false; unsigned checked=0;
    if(glob("/sys/kernel/debug/regmap/*2-0010*/registers",0,NULL,&g)) { globfree(&g); return false; }
    for(size_t i=0;i<g.gl_pathc;i++) {
        FILE *f=fopen(g.gl_pathv[i],"r"); if(!f) continue;
        unsigned reg,value; char line[128];
        while(fgets(line,sizeof(line),f)) if(sscanf(line,"%x: %x",&reg,&value)==2) {
            if(reg==0x48) { found=true; analog=(value&0x30)==0; }
            if(reg==0x4a) bypass_off=(value&0x90)==0;
            if(reg==0x3f) agc_off=value==0;
            if(analog_required && strcmp(phase,"before") && reg==0x4c && (value&0x80)) clean=false;
            if(!strcmp(phase,"cleanup")) {
                if(reg==0x23 || reg==0x24) { ++checked; if(value) clean=false; }
                if(reg==0x35 || reg==0x36) { ++checked; if(value&0x60) clean=false; }
                if(reg==0x4c) { ++checked; if(value&8) clean=false; }
            }
            if((reg>=0x10 && reg<=0x24) || (reg>=0x33 && reg<=0x36) || reg==0x3f || (reg>=0x47 && reg<=0x51))
                fprintf(stderr,"MIC_REG phase=%s %02x=%02x\n",phase,reg,value);
        }
        fclose(f);
    }
    globfree(&g); return found && (!analog_required || (analog && bypass_off && agc_off)) && clean &&
        (strcmp(phase,"cleanup") || checked==5);
}
bool mic_hardware(bool playback,unsigned source,unsigned boost,unsigned filter,
    int16_t *samples,unsigned frames,atomic_bool *cancel,atomic_uint *volume,
    mic_progress_fn progress,void *context,bool *safe)
{
    *safe=false;
    if(source>3 || boost>1 || filter>1 || !frames || frames>MIC_RATE*MIC_SECONDS || !preflight()) {
        fprintf(stderr,"MIC_PREFLIGHT_FAILED no_hardware_changed=1\n"); return false;
    }
    struct mixer *m=mixer_open(0); struct pcm *pcm=NULL;
    bool ok=false,route_available=false; const char *stage="mixer"; int old_filter=-1,old_mode=-1;
    if(!m) goto done;
    route_available=mixer_get_ctl_by_name(m,"External MIC Route")!=NULL;
    if(!playback && (source==0 || source==2) && !route_available) {
        fprintf(stderr,"MIC_EXTMIC_UNAVAILABLE ALSA route absent; J18 capture refused before hardware changes\n");
        mixer_close(m); *safe=true; return false;
    }
    struct mixer_ctl *ctl=mixer_get_ctl_by_name(m,"DAI1 ADC Filter");
    if(ctl) old_filter=mixer_ctl_get_value(ctl,0);
    ctl=mixer_get_ctl_by_name(m,"DAI1 Filter Mode");
    if(ctl) old_mode=mixer_ctl_get_value(ctl,0);
    if(old_filter<0 || old_mode<0 || !safe_gpio() || !routes_off(m) || !registers("before",true)) goto done;
    struct pcm_config config={.channels=2,.rate=MIC_RATE,.period_size=1024,.period_count=4,
        .format=PCM_FORMAT_S16_LE,.start_threshold=1024,.stop_threshold=4096,.avail_min=1024};
    stage="pcm-open";
    pcm=pcm_open(0,0,(playback?PCM_OUT:PCM_IN)|PCM_NONBLOCK|PCM_NORESTART,&config);
    if(!pcm || !pcm_is_ready(pcm)) goto done;
    stage="route";
    if(!set(m,"MIC Bias Switch",0)) goto done;
    fm_mixer_t output={m};
    unsigned old_volume=101;
    if(playback) {
        if(!set(m,"Left SPK Mixer Left DAC Switch",1) || !set(m,"Right SPK Mixer Right DAC Switch",1) ||
           !gpio(BOARD_AMP_POWER,1) || !delay(2000,cancel) ||
           !gpio(BOARD_AMP_FAULT,0) || !delay(1000,cancel)) goto done;
        old_volume=atomic_load(volume);
        if(!fm_mixer_volume(&output,old_volume,false) || atomic_load(cancel) ||
           !gpio(BOARD_AMP_UNMUTE,1)) goto done;
    } else {
        /* EXTMIC=1 retasks the MIC1 preamp to INA1/INA2 (J18).
         * In dual mode ADC left=J18, ADC right=J19; no summing. */
        if((route_available && !set(m,"External MIC Route",source==0 || source==2?1:0)) ||
           !set(m,"DAI1 Filter Mode",1) ||
           !set(m,"DAI1 ADC Filter",filter?5:0) ||
           !set(m,"ADCL Volume",0) || !set(m,"ADCR Volume",0) ||
           !set(m,"ADCL Boost Volume",0) || !set(m,"ADCR Boost Volume",0) ||
           !set(m,source==1?"Left ADC Mixer MIC2 Switch":"Left ADC Mixer MIC1 Switch",1) ||
           !set(m,source==1 || source==2?"Right ADC Mixer MIC2 Switch":"Right ADC Mixer MIC1 Switch",1) ||
           !set(m,"MIC Bias Switch",1)) goto done;
        /* Prepare powers the selected DAPM path before gain is changed. Only
         * touch PGAs actually selected, so POST_PMD can power them down. */
        if(pcm_prepare(pcm)) goto done;
        if(source!=1 && (!set(m,"MIC1 Volume",20) || !set(m,"MIC1 Boost Volume",(int)boost))) goto done;
        if((source==1 || source==2) && (!set(m,"MIC2 Volume",20) || !set(m,"MIC2 Boost Volume",(int)boost))) goto done;
    }
    if(atomic_load(cancel)) goto done;
    if(!registers("configured",true)) goto done;
    mic_level_t centered[2]; mic_levels(samples,frames,centered);
    if(playback) fprintf(stderr,"MIC_PLAY dc_removed=%.4f,%.4f digital_gain=1\n",centered[0].dc,centered[1].dc);
    fprintf(stderr,"MIC_BEGIN playback=%u source=%s boost_raw=%u pga_raw=20 filter=%u frames=%u preroll_frames=%u\n",
        playback,mic_source_name(source),boost,filter,frames,playback?0:MIC_RATE);
    unsigned done_frames=0,discard=playback?0:MIC_RATE,last_progress=0;
    uint64_t start=ms(),last=start; int16_t buffer[2048]; stage="transfer";
    while(done_frames<frames && !atomic_load(cancel)) {
        unsigned n=discard?discard:frames-done_frames; if(n>1024) n=1024;
        if(playback) {
            unsigned vol=atomic_load(volume); if(vol>100) vol=100;
            if(vol!=old_volume) {
                if(!fm_mixer_volume(&output,vol,false)) goto done;
                old_volume=vol;
            }
            for(unsigned i=0;i<n*2;i++) {
                double x=samples[done_frames*2+i]-centered[i%2].dc;
                buffer[i]=(int16_t)fmax(-32768,fmin(32767,x));
            }
        }
        int got=playback?pcm_writei(pcm,buffer,n):pcm_readi(pcm,buffer,n);
        if(got>0 && (unsigned)got<=n) {
            last=ms();
            if(discard) { discard-=(unsigned)got; if(!discard) { fprintf(stderr,"MIC_RECORD_READY speak_now=1\n"); if(!registers("running",true)) goto done; } }
            else {
                if(!playback) memcpy(samples+done_frames*2,buffer,(unsigned)got*4);
                done_frames+=(unsigned)got;
                if(done_frames-last_progress>=MIC_RATE/4 || done_frames==frames) {
                    mic_level_t level[2]; mic_levels(samples+last_progress*2,done_frames-last_progress,level);
                    progress(context,done_frames/MIC_RATE,level); last_progress=done_frames;
                }
            }
        } else if(got<0 && errno!=EAGAIN && errno!=EINTR) goto done;
        else pause_ms(3);
        if(ms()-last>2000 || ms()-start>(uint64_t)frames*1000/MIC_RATE+5000) goto done;
    }
    /* Allow the final queued playback frames to reach the DAC, cancellably. */
    if(playback && !atomic_load(cancel)) (void)delay(100,cancel);
    ok=done_frames==frames || atomic_load(cancel);
done:
    if(!ok) fprintf(stderr,"MIC_FAILED stage=%s error=%s\n",stage,pcm?pcm_get_error(pcm):"no PCM");
    bool cleaned=safe_gpio();
    if(pcm) { (void)pcm_stop(pcm); if(pcm_close(pcm)) cleaned=false; }
    if(m) {
        if(!routes_off(m)) cleaned=false;
        if(route_available && !set(m,"External MIC Route",0)) cleaned=false;
        if(old_filter>=0 && !set(m,"DAI1 ADC Filter",old_filter)) cleaned=false;
        if(old_mode>=0 && !set(m,"DAI1 Filter Mode",old_mode)) cleaned=false;
        if(!set(m,"MIC Bias Switch",0)) cleaned=false;
        mixer_close(m);
    } else cleaned=false;
    if(!preflight()) cleaned=false;
    if(!registers("cleanup",false)) cleaned=false;
    *safe=cleaned;
    fprintf(stderr,"MIC_CLEANUP safe=%u complete=%u cancelled=%u\n",cleaned,ok,atomic_load(cancel));
    return ok && cleaned;
}
