#define _GNU_SOURCE
/* Deliberately synthetic I/O boundary test. Never opens ALSA, GPIO or I2C. */
#include "components/microphone/microphone.h"
#include "src/platform/linux/board_port.h"
#include <tinyalsa/asoundlib.h>
#include <assert.h>
#include <errno.h>
#include <glob.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
struct mixer { int unused; };
struct mixer_ctl { char name[100]; int values[2]; };
struct pcm { int unused; };
static struct mixer mixer;
static struct pcm pcm;
static struct mixer_ctl controls[100]; static unsigned count;
static unsigned pins[BOARD_CONTROL_COUNT]={0,1,0,0,0,0,0,1,0};
static unsigned read_frames,calls,expected_source,expected_boost,expected_filter;
static bool prepared,closed,io_error,fail_cleanup,route_available=true;
static atomic_bool *cancel_target;
static atomic_uint *play_volume;
static unsigned play_blocks;
struct mixer *mixer_open(unsigned card) { assert(card==0); return &mixer; }
void mixer_close(struct mixer *m) { assert(m==&mixer); }
struct mixer_ctl *mixer_get_ctl_by_name(struct mixer *m,const char *name)
{
    assert(m==&mixer);
    if(!strcmp(name,"External MIC Route") && !route_available) return NULL;
    for(unsigned i=0;i<count;i++) if(!strcmp(controls[i].name,name)) return &controls[i];
    assert(count<100); snprintf(controls[count].name,100,"%s",name); return &controls[count++];
}
unsigned mixer_ctl_get_num_values(const struct mixer_ctl *c)
{ return !strncmp(c->name,"Speaker ",8) || !strncmp(c->name,"Headphone ",10) || !strncmp(c->name,"Receiver ",9)?2:1; }
int mixer_ctl_get_value(const struct mixer_ctl *c,unsigned id) { return c->values[id]; }
int mixer_ctl_set_value(struct mixer_ctl *c,unsigned id,int value)
{
    if(strstr(c->name,"Boost Volume") && (c->name[0]=='M')) assert(prepared);
    if(fail_cleanup && closed && !strcmp(c->name,"MIC Bias Switch")) return -1;
    c->values[id]=value; return 0;
}
static int value(const char *name) { return mixer_get_ctl_by_name(&mixer,name)->values[0]; }
struct pcm *pcm_open(unsigned card,unsigned device,unsigned flags,const struct pcm_config *config)
{
    assert(card==0 && device==0 && ((flags&PCM_IN)!=0)==(play_volume==NULL) && (flags&PCM_NONBLOCK) && (flags&PCM_NORESTART));
    assert(config->rate==48000 && config->channels==2 && config->format==PCM_FORMAT_S16_LE);
    prepared=closed=false; return &pcm;
}
int pcm_is_ready(const struct pcm *p) { assert(p==&pcm); return 1; }
const char *pcm_get_error(const struct pcm *p) { (void)p; return "synthetic I/O"; }
int pcm_prepare(struct pcm *p) { assert(p==&pcm); prepared=true; return 0; }
int pcm_stop(struct pcm *p) { assert(p==&pcm); return 0; }
int pcm_close(struct pcm *p) { assert(p==&pcm); closed=true; return 0; }
int pcm_writei(struct pcm *p,const void *data,unsigned frames) {
    assert(p==&pcm && play_volume && data && frames==1024);
    const int raw[]={0,13,0};
    const int gate[]={0,1,0};
    assert(play_blocks<3 && pins[BOARD_AMP_UNMUTE]);
    for(unsigned i=0;i<2;++i) {
        assert(mixer_get_ctl_by_name(&mixer,"Speaker Volume")->values[i]==raw[play_blocks]);
        assert(mixer_get_ctl_by_name(&mixer,"Speaker Switch")->values[i]==gate[play_blocks]);
        assert(!mixer_get_ctl_by_name(&mixer,"Headphone Switch")->values[i]);
    }
    atomic_store(play_volume,play_blocks==0?50:0);
    ++play_blocks;
    return (int)frames;
}
int pcm_readi(struct pcm *p,void *data,unsigned frames)
{
    assert(p==&pcm && prepared);
    assert(pins[BOARD_AMP_POWER]==0 && pins[BOARD_AMP_UNMUTE]==0);
    assert(value("MIC Bias Switch")==1);
    assert(value("External MIC Route")==((expected_source==0 || expected_source==2)?1:0));
    assert(value("DAI1 ADC Filter")== (expected_filter?5:0));
    assert(value("DAI1 Filter Mode")==1);
    assert(value("Left ADC Mixer MIC1 Switch")== (expected_source!=1));
    assert(value("Right ADC Mixer MIC2 Switch")== (expected_source==1 || expected_source==2));
    assert(value("Left ADC Mixer INA1 Switch")==0 && value("Right ADC Mixer INB2 Switch")==0);
    if(expected_source!=1) assert(value("MIC1 Boost Volume")== (int)expected_boost);
    if(expected_source==1 || expected_source==2) assert(value("MIC2 Boost Volume")== (int)expected_boost);
    calls++;
    if(io_error && calls>8) { errno=EIO; return -1; }
    if(calls==1) { errno=EAGAIN; return -1; }
    unsigned n=frames>257?257:frames; int16_t *s=data;
    for(unsigned i=0;i<n;i++) { s[2*i]=111; s[2*i+1]=222; }
    read_frames+=n;
    if(cancel_target && calls>8) atomic_store(cancel_target,true);
    return (int)n;
}
bool board_read(board_control_t pin,unsigned *out) { *out=pins[pin]; return true; }
bool board_request(board_control_t pin,unsigned v) { pins[pin]=v; return true; }
int __wrap_glob(const char *pattern,int flags,int (*err)(const char *,int),glob_t *out)
{
    (void)pattern; (void)flags; (void)err;
    static char *paths[]={"mock-registers",NULL}; memset(out,0,sizeof(*out)); out->gl_pathc=1; out->gl_pathv=paths; return 0;
}
void __wrap_globfree(glob_t *out) { (void)out; }
FILE *__wrap_fopen(const char *path,const char *mode)
{
    (void)mode; static char buffer[200];
    if(!strcmp(path,"/proc/sys/kernel/tainted")) return fmemopen("0\n",2,"r");
    assert(!strcmp(path,"mock-registers"));
    snprintf(buffer,sizeof(buffer),"23: %02x\n24: %02x\n35: %02x\n36: %02x\n48: %02x\n4c: %02x\n3f: 00\n4a: 00\n",
        value("Left ADC Mixer MIC1 Switch")*128+value("Left ADC Mixer MIC2 Switch")*64,
        value("Right ADC Mixer MIC1 Switch")*128+value("Right ADC Mixer MIC2 Switch")*64,
        closed?0:32,closed?0:32,value("External MIC Route"),value("MIC Bias Switch")*8);
    return fmemopen(buffer,strlen(buffer),"r");
}
const char *mic_source_name(unsigned s) { (void)s; return "synthetic"; }
static void progress(void *context,unsigned elapsed,const mic_level_t *levels)
{ (void)context; assert(elapsed<=10); if(!play_volume) assert(levels[0].peak==111 && levels[1].peak==222); }
int main(void)
{
    int16_t *data=calloc(MIC_RATE*MIC_SECONDS,4); assert(data);
    atomic_bool cancel=false; atomic_uint volume=25; bool safe=false;
    for(unsigned source=0;source<4;source++) {
        expected_source=source; expected_boost=source%2; expected_filter=source%2; read_frames=calls=0;
        assert(mic_hardware(false,source,expected_boost,expected_filter,data,MIC_RATE*MIC_SECONDS,&cancel,&volume,progress,NULL,&safe));
        assert(safe && read_frames==MIC_RATE*(MIC_SECONDS+1));
        assert(value("External MIC Route")==0 && value("MIC Bias Switch")==0 && value("DAI1 ADC Filter")==0);
        assert(value("DAI1 Filter Mode")==0);
    }
    route_available=false; expected_source=0; read_frames=calls=0;
    assert(!mic_hardware(false,0,0,0,data,MIC_RATE*MIC_SECONDS,&cancel,&volume,progress,NULL,&safe));
    assert(safe && read_frames==0);
    route_available=true;
    expected_source=1; expected_boost=expected_filter=0; read_frames=calls=0; io_error=true;
    assert(!mic_hardware(false,1,0,0,data,MIC_RATE*MIC_SECONDS,&cancel,&volume,progress,NULL,&safe) && safe);
    io_error=false; calls=0; cancel_target=&cancel;
    assert(mic_hardware(false,1,0,0,data,MIC_RATE*MIC_SECONDS,&cancel,&volume,progress,NULL,&safe) && safe);
    cancel_target=NULL; atomic_store(&cancel,false); calls=0; fail_cleanup=true;
    assert(!mic_hardware(false,1,0,0,data,MIC_RATE*MIC_SECONDS,&cancel,&volume,progress,NULL,&safe) && !safe);
    fail_cleanup=false; atomic_store(&volume,0); play_volume=&volume;
    assert(mic_hardware(true,1,0,0,data,3072,&cancel,&volume,progress,NULL,&safe));
    assert(safe && play_blocks==3 && !value("Speaker Switch") && !value("Headphone Switch"));
    free(data); puts("PASS synthetic hardware boundary: J18 route guard, four source routes, gain/filter, preroll, partial reads, EAGAIN, EIO, cancel, cleanup failure"); return 0;
}
