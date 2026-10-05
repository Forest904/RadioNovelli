#define _GNU_SOURCE
#include "platform/cd_audio.h"
#include "platform/board_port.h"
#include <tinyalsa/asoundlib.h>
#include <assert.h>
#include <errno.h>
#include <fcntl.h>
#include <linux/cdrom.h>
#include <stdarg.h>
#include <stdatomic.h>
#include <stdio.h>
#include <string.h>
#include <time.h>
#include <unistd.h>

struct pcm { int unused; };
struct mixer { int unused; };
struct mixer_ctl { const char *name; unsigned count; int value[2]; };
static struct pcm fake_pcm;
static struct mixer fake_mixer;
static struct mixer_ctl controls[]={
    {"Speaker Volume",2,{0,0}}, {"Speaker Switch",2,{0,0}},
    {"Left SPK Mixer INB1 Switch",1,{0,0}}, {"Right SPK Mixer INB2 Switch",1,{0,0}},
    {"Left SPK Mixer Left DAC Switch",1,{0,0}}, {"Right SPK Mixer Right DAC Switch",1,{0,0}}
};
static unsigned pins[BOARD_CONTROL_COUNT], writes, pcm_opens, pcm_closes;
static bool disc_present;
static unsigned sectors_per_track=6;
static atomic_uint track2_first_reads;
bool board_request(board_control_t p,unsigned v) { pins[p]=v; return true; }
bool board_read(board_control_t p,unsigned *v) { *v=pins[p]; return true; }
struct mixer *mixer_open(unsigned card) { assert(card==0); return &fake_mixer; }
void mixer_close(struct mixer *m) { assert(m==&fake_mixer); }
struct mixer_ctl *mixer_get_ctl_by_name(struct mixer *m,const char *name)
{
    assert(m==&fake_mixer);
    for(unsigned i=0;i<sizeof(controls)/sizeof(*controls);++i)
        if(!strcmp(controls[i].name,name)) return &controls[i];
    return NULL;
}
unsigned mixer_ctl_get_num_values(const struct mixer_ctl *c) { return c->count; }
int mixer_ctl_set_value(struct mixer_ctl *c,unsigned i,int v) { if(i>=c->count) return -1; c->value[i]=v; return 0; }
int mixer_ctl_get_value(const struct mixer_ctl *c,unsigned i) { return i<c->count?c->value[i]:-1; }
struct pcm *pcm_open(unsigned card,unsigned device,unsigned flags,const struct pcm_config *config)
{
    assert(card==0 && device==0 && flags==PCM_OUT);
    assert(config->rate==44100 && config->channels==2 && config->period_size==588 &&
        config->format==PCM_FORMAT_S16_LE);
    ++pcm_opens; return &fake_pcm;
}
int pcm_is_ready(const struct pcm *p) { return p==&fake_pcm; }
int pcm_close(struct pcm *p) { assert(p==&fake_pcm); ++pcm_closes; return 0; }
int pcm_stop(struct pcm *p) { assert(p==&fake_pcm); return 0; }
int pcm_prepare(struct pcm *p) { assert(p==&fake_pcm); return 0; }
int pcm_writei(struct pcm *p,const void *data,unsigned frames)
{
    assert(p==&fake_pcm && frames==588);
    const unsigned char *bytes=data;
    assert(bytes[0]==0x8d && bytes[1]==0x04); /* 0x1234 >> 2, no byte swap. */
    ++writes; usleep(12000); return (int)frames;
}
int __wrap_open(const char *path,int flags,...)
{ assert(!strcmp(path,"/dev/sr0") && (flags&O_NONBLOCK)); return 42; }
int __wrap_ioctl(int fd,unsigned long request,...)
{
    assert(fd==42);
    va_list args; va_start(args,request);
    if(request==CDROM_DRIVE_STATUS) { va_end(args); return disc_present?CDS_DISC_OK:CDS_NO_DISC; }
    if(request==CDROM_DISC_STATUS) { va_end(args); return disc_present?CDS_AUDIO:CDS_NO_INFO; }
    void *arg=va_arg(args,void *); va_end(args);
    if(request==CDROMREADTOCHDR) {
        struct cdrom_tochdr *h=arg; h->cdth_trk0=1; h->cdth_trk1=2; return 0;
    }
    if(request==CDROMREADTOCENTRY) {
        struct cdrom_tocentry *e=arg;
        unsigned sector=e->cdte_track==1?0:e->cdte_track==2?sectors_per_track:2*sectors_per_track;
        e->cdte_ctrl=0; e->cdte_addr.msf.minute=0;
        e->cdte_addr.msf.second=2+sector/75;
        e->cdte_addr.msf.frame=sector%75; return 0;
    }
    if(request==CDROMREADAUDIO) {
        struct cdrom_read_audio *r=arg; assert(r->nframes==1 && (unsigned)r->addr.lba<2*sectors_per_track);
        if(sectors_per_track==75 && r->addr.lba==75) atomic_fetch_add(&track2_first_reads,1);
        unsigned char *bytes=r->buf;
        for(unsigned i=0;i<CD_FRAMESIZE_RAW;i+=2) { bytes[i]=0x34; bytes[i+1]=0x12; }
        return 0;
    }
    if(request==CDROM_LOCKDOOR || request==CDROMEJECT) return 0;
    assert(0); return -1;
}
static void wait_state(cd_audio_t *cd,cd_state_t state)
{
    for(unsigned i=0;i<1000;++i) {
        if(cd_audio_snapshot(cd).state==state) return;
        usleep(5000);
    }
    fprintf(stderr,"timed out state=%u got=%u\n",state,cd_audio_snapshot(cd).state); assert(0);
}
static void send_command(cd_audio_t *cd,cd_command_t command)
{
    for(unsigned i=0;i<100;++i) {
        if(cd_audio_command(cd,command)) return;
        usleep(5000);
    }
    assert(0);
}
int main(void)
{
    pins[BOARD_AMP_FAULT]=1;
    cd_audio_t cd; audio_port_t port=cd_audio_port(&cd,(audio_port_t){0});
    assert(cd.running);
    assert(cd_audio_command(&cd,CD_CMD_REFRESH));
    wait_state(&cd,CD_ABSENT);
    assert(cd_audio_snapshot(&cd).count==0 && !writes);
    disc_present=true;
    assert(cd_audio_command(&cd,CD_CMD_REFRESH));
    wait_state(&cd,CD_READY);
    cd_snapshot_t s=cd_audio_snapshot(&cd);
    assert(s.count==2 && s.tracks[0]==1 && s.tracks[1]==2);
    assert(port.start(port.context,RADIO_CD,0,1,0));
    bool started=false,ended=false;
    for(unsigned i=0;i<1500 && !ended;++i) {
        audio_result_t result;
        if(port.poll(port.context,0,&result)) {
            if(result.event==AUDIO_STARTED) started=true;
            if(result.event==AUDIO_ENDED) ended=true;
            assert(result.event!=AUDIO_FAILED);
        }
        usleep(5000);
    }
    assert(started && ended && writes==12 && pcm_opens==1 && pcm_closes==1);
    assert(!port.stop(port.context,2));
    bool released=false;
    for(unsigned i=0;i<500 && !released;++i) {
        audio_result_t result;
        if(port.poll(port.context,0,&result) && result.event==AUDIO_RELEASED) released=true;
        usleep(5000);
    }
    assert(released && pins[BOARD_AMP_UNMUTE]==0 && pins[BOARD_AMP_POWER]==0);
    sectors_per_track=75;
    send_command(&cd,CD_CMD_REFRESH);
    wait_state(&cd,CD_READY);
    assert(port.start(port.context,RADIO_CD,1,3,0));
    wait_state(&cd,CD_PLAYING);
    for(unsigned i=0;i<100 && cd_audio_snapshot(&cd).track!=2;++i) usleep(5000);
    assert(cd_audio_snapshot(&cd).track==2);
    send_command(&cd,CD_CMD_PAUSE);
    wait_state(&cd,CD_PAUSED);
    unsigned paused_writes=writes;
    usleep(50000);
    assert(writes==paused_writes && pins[BOARD_AMP_UNMUTE]==0);
    send_command(&cd,CD_CMD_RESUME);
    wait_state(&cd,CD_PLAYING);
    send_command(&cd,CD_CMD_SEEK_BACK);
    send_command(&cd,CD_CMD_SEEK_FORWARD);
    send_command(&cd,CD_CMD_REPEAT);
    send_command(&cd,CD_CMD_SHUFFLE);
    for(unsigned i=0;i<100 && !cd_audio_snapshot(&cd).shuffle;++i) usleep(5000);
    s=cd_audio_snapshot(&cd);
    assert(s.repeat && s.shuffle);
    for(unsigned i=0;i<500 && atomic_load(&track2_first_reads)<2;++i) usleep(5000);
    assert(atomic_load(&track2_first_reads)>=2 && cd_audio_snapshot(&cd).track==2);
    assert(!port.stop(port.context,4));
    released=false;
    for(unsigned i=0;i<500 && !released;++i) {
        audio_result_t result;
        if(port.poll(port.context,0,&result) && result.event==AUDIO_RELEASED) released=true;
        usleep(5000);
    }
    assert(released && pins[BOARD_AMP_UNMUTE]==0 && pins[BOARD_AMP_POWER]==0);
    assert(cd_audio_command(&cd,CD_CMD_EJECT));
    wait_state(&cd,CD_ABSENT);
    assert(cd_audio_close(&cd));
    assert(pins[BOARD_DVD_POWER]==0);
    puts("CD_AUDIO_TEST_PASS absent TOC 12 sectors S16_LE -12dB end release eject safe");
    return 0;
}
