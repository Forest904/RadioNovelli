#define _GNU_SOURCE
#include "src/platform/audio/eq_settings.h"
#include "src/platform/media/cd_audio.h"
#include "src/platform/media/local_video.h"
#include "src/platform/audio/web_audio.h"
#include "src/platform/linux/board_port.h"
#include "src/platform/audio/web_pcm.h"
#include "src/services/media/web_decode.h"
#include <tinyalsa/asoundlib.h>
#include <assert.h>
#include <errno.h>
#include <fcntl.h>
#include <linux/cdrom.h>
#include <stdarg.h>
#include <scsi/sg.h>
#include <stdatomic.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <sys/wait.h>
#include <unistd.h>

struct pcm { int unused; };
struct mixer { int unused; };
struct mixer_ctl { const char *name; unsigned count; int value[2]; };
static struct pcm fake_pcm;
static struct mixer fake_mixer;
static struct mixer_ctl controls[]={
    {"Speaker Volume",2,{0,0}}, {"Speaker Switch",2,{0,0}}, {"Headphone Switch",2,{0,0}},
    {"Left SPK Mixer INB1 Switch",1,{0,0}}, {"Right SPK Mixer INB2 Switch",1,{0,0}},
    {"Left SPK Mixer Left DAC Switch",1,{0,0}}, {"Right SPK Mixer Right DAC Switch",1,{0,0}}
};
static unsigned pins[BOARD_CONTROL_COUNT], writes, pcm_opens, pcm_closes;
static atomic_bool disc_present, data_disc, drive_missing;
static atomic_bool absent_during_identification;
static atomic_bool tray_open;
static atomic_uint tur_samples;
static atomic_bool drive_not_ready;
static uint32_t now_ms(void);
static uint32_t dvd_enabled_at;
static bool pioneer_fixture;
static atomic_uint early_identifications;
static atomic_bool ready_after_identification;
static atomic_uint drive_opens,ejects;
static unsigned sectors_per_track=6;
static atomic_uint track2_first_reads;
static atomic_bool read_fail_once;
static atomic_uint transient_failures;
static atomic_uint batch_reads;
static atomic_bool reject_batch_once;
static atomic_uint single_fallback_reads;
static atomic_bool bt_link;
static atomic_uint bt_writes,bt_opens,bt_closes;
static bool fail_bt_open;
static atomic_uint web_pcm_opens,web_pcm_closes,web_pcm_writes;
bool web_pcm_open(unsigned rate)
{ assert(rate==48000 && !pins[BOARD_AMP_POWER] && !pins[BOARD_AMP_UNMUTE]);
  atomic_fetch_add(&web_pcm_opens,1); return true; }
bool web_pcm_route(output_endpoint_t output) { (void)output; return true; }
bool web_pcm_volume(unsigned volume,bool muted)
{ (void)muted; assert(volume<=100); return true; }
int web_pcm_write(const int16_t *samples,unsigned frames)
{ (void)samples; atomic_fetch_add(&web_pcm_writes,1); usleep(1000); return (int)frames; }
bool web_pcm_reset(void) { return true; }
bool web_pcm_close(void)
{ assert(!pins[BOARD_AMP_UNMUTE]); atomic_fetch_add(&web_pcm_closes,1); return true; }
static bool upstream_start(void *context,radio_source_t source,unsigned item,
                           uint32_t request,uint32_t now)
{ (void)context;(void)source;(void)item;(void)request;(void)now; return false; }
static bool upstream_stop(void *context,uint32_t request)
{ (void)context;(void)request; return true; }
static bool upstream_poll(void *context,uint32_t now,audio_result_t *result)
{ (void)context;(void)now;(void)result; return false; }
void fm_scan_cancel(fm_scan_t *s) { atomic_store(&s->cancel,true); }
void fm_scan_poll(fm_scan_t *s) { (void)s; }
static audio_output_state_t output_state;
void bt_output_publish(const char *address) { atomic_store(&bt_link,address && *address); }
bool bt_output_target(char address[18])
{ if(!atomic_load(&bt_link)) { address[0]=0; return false; } strcpy(address,"F0:D3:1F:3D:29:F7"); return true; }
void bt_output_lock_target(const char *address) { (void)address; }
bool bt_output_preferred(char address[18]) { address[0]=0; return false; }
void bt_output_set_state(audio_output_state_t state) { output_state=state; }
audio_output_state_t bt_output_state(void) { return output_state; }
bool bt_output_open(bt_output_t *b,const char address[18],unsigned rate)
{
    assert(rate==48000 && !strcmp(address,"F0:D3:1F:3D:29:F7"));
    assert(!pins[BOARD_AMP_POWER] && !pins[BOARD_AMP_UNMUTE]);
    if(fail_bt_open) return false;
    *b=(bt_output_t){.fd=99,.pid=1,.rate=rate}; strcpy(b->address,address);
    atomic_fetch_add(&bt_opens,1); return true;
}
int bt_output_write(bt_output_t *b,const int16_t *data,unsigned frames,unsigned volume,bool muted)
{
    assert(b->fd==99 && frames==640 && volume<=100);
    assert(!pins[BOARD_AMP_POWER] && !pins[BOARD_AMP_UNMUTE]);
    assert(data[0]==0x048d && data[1]==0x048d);
    assert(data[160*2]==0x048d+147 && data[160*2+1]==0x048d+147);
    assert(data[320*2]==0x048d+294 && data[320*2+1]==0x048d+294);
    (void)muted;
    atomic_fetch_add(&bt_writes,1); usleep(12000); return (int)frames;
}
bool bt_output_close(bt_output_t *b)
{ if(b->fd>=0) atomic_fetch_add(&bt_closes,1); b->fd=-1; b->pid=0; return true; }
bool board_request(board_control_t p,unsigned v) { if(p==BOARD_DVD_POWER && v) dvd_enabled_at=now_ms(); pins[p]=v; return true; }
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
        config->period_count==16 && config->start_threshold==4704 &&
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
    assert(eq_settings_state()==EQ_RUNNING);
    const unsigned char *bytes=data;
    assert(bytes[0]==0x8d && bytes[1]==0x04); /* 0x1234 >> 2, no byte swap. */
    ++writes; usleep(12000); return (int)frames;
}
FILE *__real_fopen(const char *path,const char *mode);
FILE *__wrap_fopen(const char *path,const char *mode)
{
    static char vendor[]="PIONEER \n", model[]="DVD-RW  DVR-K06 \n", rev[]="Q609\n";
    const char prefix[]="/sys/block/sr0/device/";
    if(strncmp(path,prefix,sizeof(prefix)-1)) return __real_fopen(path,mode);
    const char *field=path+sizeof(prefix)-1;
    if(!pioneer_fixture) { errno=ENOENT; return NULL; }
    char *value=NULL;
    if(!strcmp(field,"vendor")) value=vendor;
    if(!strcmp(field,"model")) value=model;
    if(!strcmp(field,"rev")) value=rev;
    assert(value && !strcmp(mode,"r"));
    return fmemopen(value,strlen(value),"r");
}
int __wrap_open(const char *path,int flags,...)
{
    assert(!strcmp(path,"/dev/sr0") && (flags&O_NONBLOCK));
    if(pioneer_fixture) assert(!dvd_enabled_at && !pins[BOARD_DVD_POWER]);
    else assert(pins[BOARD_DVD_POWER] && now_ms()-dvd_enabled_at>=5000);
    if(atomic_load(&drive_missing)) { errno=ENOENT; return -1; }
    atomic_fetch_add(&drive_opens,1);
    int pipefd[2]; assert(pipe(pipefd)==0);
    assert(dup2(pipefd[0],42)==42); close(pipefd[0]); close(pipefd[1]);
    return 42;
}
int __wrap_ioctl(int fd,unsigned long request,...)
{
    assert(fd==42 || request==CDROM_SEND_PACKET);
    va_list args; va_start(args,request);
    if(request==CDROM_DRIVE_STATUS) { va_end(args); if(atomic_load(&tray_open)) return CDS_TRAY_OPEN; if(atomic_load(&drive_not_ready)) return CDS_DRIVE_NOT_READY; return disc_present?CDS_DISC_OK:CDS_NO_DISC; }
    if(request==CDROM_DISC_STATUS) {
        va_end(args);
        if(atomic_load(&drive_not_ready)) {
            atomic_fetch_add(&early_identifications,1);
            if(atomic_load(&ready_after_identification)) atomic_store(&drive_not_ready,false);
            return CDS_AUDIO;
        }
        if(atomic_exchange(&absent_during_identification,false)) return CDS_NO_DISC;
        return disc_present?(atomic_load(&data_disc)?CDS_DATA_1:CDS_AUDIO):CDS_NO_INFO;
    }
    void *arg=va_arg(args,void *); va_end(args);
    if(request==SG_IO) {
        sg_io_hdr_t *io=arg;
        unsigned char tur[6]={0};
        assert(io->cmd_len==6 && !memcmp(io->cmdp,tur,6) && io->dxfer_direction==SG_DXFER_NONE);
        atomic_fetch_add(&tur_samples,1);
        errno=ENOTTY;
        return -1;
    }
    if(request==CDROM_SEND_PACKET) {
        struct cdrom_generic_command *packet=arg;
        assert(packet->cmd[2]==5 && packet->buflen>=22);
        unsigned char title[22]={0,20,0,0,0x80,1,0,0,'S','o','l','e'};
        memcpy(packet->buffer,title,sizeof(title));
        return 0;
    }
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
        if(atomic_exchange(&read_fail_once,false)) {
            atomic_fetch_add(&transient_failures,1); errno=EIO; return -1;
        }
        struct cdrom_read_audio *r=arg;
        assert(r->nframes>=1 && r->nframes<=8);
        assert((unsigned)r->addr.lba+(unsigned)r->nframes<=2*sectors_per_track);
        if(r->nframes>1) atomic_fetch_add(&batch_reads,1);
        if(r->nframes>1 && atomic_exchange(&reject_batch_once,false)) { errno=EINVAL; return -1; }
        if(r->nframes==1) atomic_fetch_add(&single_fallback_reads,1);
        if(sectors_per_track==75 && r->addr.lba==75) atomic_fetch_add(&track2_first_reads,1);
        unsigned char *bytes=r->buf;
        for(unsigned i=0;i<(unsigned)r->nframes*CD_FRAMESIZE_RAW;i+=4) {
            unsigned sample=0x1234+i%CD_FRAMESIZE_RAW;
            bytes[i]=(unsigned char)sample; bytes[i+1]=(unsigned char)(sample>>8);
            bytes[i+2]=(unsigned char)sample; bytes[i+3]=(unsigned char)(sample>>8);
        }
        return 0;
    }
    if(request==CDROMEJECT) { atomic_fetch_add(&ejects,1); return 0; }
    if(request==CDROM_LOCKDOOR) return 0;
    assert(0); return -1;
}
static void wait_state(cd_audio_t *cd,cd_state_t state)
{
    for(unsigned i=0;i<1500;++i) {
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
static uint32_t now_ms(void)
{
    struct timespec now; clock_gettime(CLOCK_MONOTONIC,&now);
    return (uint32_t)((uint64_t)now.tv_sec*1000+now.tv_nsec/1000000);
}
static void wait_player(player_t *player,player_status_t state)
{
    uint32_t began=now_ms();
    while(player->status!=state && now_ms()-began<8000) {
        player_poll(player,now_ms()); usleep(5000);
    }
    assert(player->status==state);
}
int main(int argc,char **argv)
{
    if(argc==3 && !strcmp(argv[1],"--web-decode")) return web_decode(argv[2]);
    if(argc==5 && !strcmp(argv[1],"--local-video")) {
        assert(!strcmp(argv[4],"-1") && fcntl(atoi(argv[2]),F_GETFD)>=0);
        const char *result=getenv("RADIO_TEST_DVD_RESULT");
        assert(result);
        if(!strcmp(result,"slow")) sleep(20);
        return atoi(result);
    }
    assert(argc==2);
    pins[BOARD_AMP_FAULT]=1;
    fm_scan_t scan={0}; atomic_init(&scan.released,true); atomic_init(&scan.cancel,false);
    audio_port_t upstream={.start=upstream_start,.stop=upstream_stop,.poll=upstream_poll};
    cd_audio_t cd; audio_port_t port=cd_audio_port(&cd,upstream,&scan);
    if(!strcmp(argv[1],"--pioneer-low")) {
        pioneer_fixture=true;
        send_command(&cd,CD_CMD_REFRESH);
        wait_state(&cd,CD_ABSENT);
        disc_present=true;
        send_command(&cd,CD_CMD_REFRESH);
        wait_state(&cd,CD_READY);
        assert(cd_audio_snapshot(&cd).count==2);
        assert(atomic_load(&drive_opens)==1 && !dvd_enabled_at);
        send_command(&cd,CD_CMD_EJECT);
        wait_state(&cd,CD_REARMING);
        uint32_t began=now_ms();
        assert(!cd_audio_command(&cd,CD_CMD_REFRESH));
        assert(!port.start(port.context,RADIO_CD,0,1,0));
        while(cd_audio_snapshot(&cd).state==CD_REARMING && now_ms()-began<CD_PIONEER_REARM_MS+1000)
            usleep(10000);
        assert(now_ms()-began>=CD_PIONEER_REARM_MS-100);
        wait_state(&cd,CD_ABSENT);
        assert(atomic_load(&drive_opens)==1 && atomic_load(&ejects)==1 && !dvd_enabled_at);
        assert(cd_audio_close(&cd));
        return 0;
    }
    if(!strcmp(argv[1],"--dvd-errors")) {
        pioneer_fixture=true;
        atomic_store(&drive_missing,true);
        send_command(&cd,CD_CMD_REFRESH);
        wait_state(&cd,CD_DRIVE_ERROR);
        assert(!atomic_load(&drive_opens) && !atomic_load(&ejects));
        assert(cd_audio_close(&cd));

        pioneer_fixture=false;
        atomic_store(&drive_missing,false);
        disc_present=true;
        atomic_store(&data_disc,true);
        (void)cd_audio_port(&cd,upstream,&scan);
        char runtime_missing[8];
        snprintf(runtime_missing,sizeof(runtime_missing),"%d",LOCAL_VIDEO_RUNTIME_MISSING);
        assert(!setenv("RADIO_TEST_DVD_RESULT",runtime_missing,1));
        send_command(&cd,CD_CMD_REFRESH);
        wait_state(&cd,CD_DVD_RUNTIME_ERROR);
        assert(pins[BOARD_DVD_POWER] && atomic_load(&drive_opens)==1 && !atomic_load(&ejects));
        assert(!setenv("RADIO_TEST_DVD_RESULT","0",1));
        send_command(&cd,CD_CMD_REFRESH);
        wait_state(&cd,CD_DVD_READ_ERROR);
        assert(pins[BOARD_DVD_POWER] && atomic_load(&drive_opens)==1 && !atomic_load(&ejects));
        disc_present=false;
        send_command(&cd,CD_CMD_CHECK_DISC);
        wait_state(&cd,CD_ABSENT);
        assert(pins[BOARD_DVD_POWER] && !cd_audio_snapshot(&cd).dvd_title);

        disc_present=true;
        assert(!setenv("RADIO_TEST_DVD_RESULT","102",1));
        send_command(&cd,CD_CMD_REFRESH);
        wait_state(&cd,CD_DVD_READY);
        assert(cd_audio_snapshot(&cd).dvd_title==2);
        assert(!setenv("RADIO_TEST_DVD_RESULT","slow",1));
        send_command(&cd,CD_CMD_REFRESH);
        wait_state(&cd,CD_DVD_OPENING);
        send_command(&cd,CD_CMD_EJECT);
        wait_state(&cd,CD_ABSENT);
        assert(pins[BOARD_DVD_POWER] && atomic_load(&drive_opens)==1 && atomic_load(&ejects)==1);
        send_command(&cd,CD_CMD_REFRESH);
        wait_state(&cd,CD_DVD_OPENING);
        atomic_fetch_add(&cd.probe_generation,1);
        wait_state(&cd,CD_DVD_CANCELLED);
        assert(!cd_audio_snapshot(&cd).dvd_title && atomic_load(&ejects)==1);
        assert(cd_audio_close(&cd));
        assert(!pins[BOARD_DVD_POWER] && waitpid(-1,NULL,WNOHANG)==-1 && errno==ECHILD);
        return 0;
    }
    scan.running=true;
    assert(port.start(port.context,RADIO_CD,0,100,0));
    assert(atomic_load(&scan.cancel));
    usleep(50000);
    assert(!pins[BOARD_AMP_POWER] && !pcm_opens);
    assert(!port.stop(port.context,101));
    audio_result_t deferred_result;
    for(unsigned i=0;i<10;++i) {
        assert(!port.poll(port.context,0,&deferred_result));
        usleep(5000);
    }
    scan.running=false;
    bool deferred_released=false;
    for(unsigned i=0;i<100 && !deferred_released;++i) {
        deferred_released=port.poll(port.context,0,&deferred_result);
        usleep(5000);
    }
    assert(deferred_released && deferred_result.event==AUDIO_RELEASED && !pcm_opens);
    atomic_store(&scan.released,false);
    assert(!port.start(port.context,RADIO_CD,0,102,0));
    atomic_store(&scan.released,true);
    assert(cd.running);
    assert(cd_audio_command(&cd,CD_CMD_REFRESH));
    wait_state(&cd,CD_ABSENT);
    assert(cd_audio_snapshot(&cd).count==0 && !writes);
    /* Empty-media refreshes must not power-cycle a slot-loading drive. */
    usleep(50000);
    unsigned before=atomic_load(&drive_opens);
    assert(pins[BOARD_DVD_POWER] && !atomic_load(&ejects));
    send_command(&cd,CD_CMD_REFRESH);
    usleep(50000);
    wait_state(&cd,CD_ABSENT);
    assert(pins[BOARD_DVD_POWER] && atomic_load(&drive_opens)==before);
    assert(!atomic_load(&ejects));
    /* A readiness deadline must not cut power or reopen the descriptor.
     * No TOC/PCM is accepted until a subsequent ready response. */
    atomic_store(&drive_not_ready,true);
    send_command(&cd,CD_CMD_REFRESH);
    wait_state(&cd,CD_READING);
    for(unsigned i=0;i<2600 && cd_audio_snapshot(&cd).state==CD_READING;++i) usleep(5000);
    assert(cd_audio_snapshot(&cd).state==CD_WAITING);
    usleep(50000);
    assert(pins[BOARD_DVD_POWER] && atomic_load(&drive_opens)==before && !pcm_opens);
    assert(atomic_load(&early_identifications)==1);
    send_command(&cd,CD_CMD_REFRESH);
    wait_state(&cd,CD_READING);
    atomic_store(&drive_not_ready,false);
    wait_state(&cd,CD_ABSENT);
    assert(atomic_load(&early_identifications)==1);
    send_command(&cd,CD_CMD_EJECT);
    for(unsigned i=0;i<1000 && !atomic_load(&ejects);++i) usleep(5000);
    assert(atomic_load(&ejects)==1 && atomic_load(&drive_opens)==before);
    wait_state(&cd,CD_ABSENT);
    atomic_store(&tray_open,true);
    send_command(&cd,CD_CMD_REFRESH);
    for(unsigned i=0;i<200 && !atomic_load(&tur_samples);++i) usleep(5000);
    assert(atomic_load(&tur_samples)==1);
    wait_state(&cd,CD_ABSENT);
    atomic_store(&tray_open,false);
    disc_present=true;
    atomic_store(&absent_during_identification,true);
    send_command(&cd,CD_CMD_REFRESH);
    for(unsigned i=0;i<200 && atomic_load(&absent_during_identification);++i) usleep(5000);
    assert(!atomic_load(&absent_during_identification));
    wait_state(&cd,CD_ABSENT);
    assert(pins[BOARD_DVD_POWER] && atomic_load(&ejects)==1 && !pcm_opens);
    atomic_store(&drive_not_ready,true);
    atomic_store(&ready_after_identification,true);
    assert(cd_audio_command(&cd,CD_CMD_REFRESH));
    wait_state(&cd,CD_READY);
    assert(atomic_load(&early_identifications)==2);
    assert(atomic_load(&drive_opens)==before);
    cd_snapshot_t s=cd_audio_snapshot(&cd);
    assert(s.count==2 && s.tracks[0]==1 && s.tracks[1]==2);
    for(unsigned i=0;i<100 && !s.titles[0][0];++i) { usleep(1000); s=cd_audio_snapshot(&cd); }
    assert(!strcmp(s.titles[0],"Sole") && !s.titles[1][0]);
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
    assert(atomic_load(&batch_reads)>0);
    assert(!port.stop(port.context,2));
    bool released=false;
    for(unsigned i=0;i<500 && !released;++i) {
        audio_result_t result;
        if(port.poll(port.context,0,&result) && result.event==AUDIO_RELEASED) released=true;
        usleep(5000);
    }
    assert(released && pins[BOARD_AMP_UNMUTE]==0 && pins[BOARD_AMP_POWER]==0);
    sectors_per_track=75;
    unsigned batch_before_fallback=atomic_load(&batch_reads);
    atomic_store(&reject_batch_once,true);
    send_command(&cd,CD_CMD_REFRESH);
    wait_state(&cd,CD_READY);
    assert(port.start(port.context,RADIO_CD,1,3,0));
    wait_state(&cd,CD_PLAYING);
    for(unsigned i=0;i<100 && cd_audio_snapshot(&cd).track!=2;++i) usleep(5000);
    assert(cd_audio_snapshot(&cd).track==2);
    assert(atomic_load(&single_fallback_reads)>0);
    assert(atomic_load(&batch_reads)==batch_before_fallback+1);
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
    /* Connect during CD playback: speaker route must be closed first. */
    unsigned speaker_before=pcm_opens;
    assert(port.start(port.context,RADIO_CD,0,5,0));
    wait_state(&cd,CD_PLAYING);
    assert(pins[BOARD_AMP_POWER] && pcm_opens==speaker_before+1);
    bt_output_publish("F0:D3:1F:3D:29:F7");
    for(unsigned i=0;i<500 && atomic_load(&bt_writes)<5;++i) usleep(5000);
    assert(atomic_load(&bt_writes)>=5 && cd.bt_mode && !pins[BOARD_AMP_POWER]);
    assert(!port.stop(port.context,6));
    released=false;
    for(unsigned i=0;i<500 && !released;++i) {
        audio_result_t result;
        if(port.poll(port.context,0,&result) && result.event==AUDIO_RELEASED) released=true;
        usleep(5000);
    }
    assert(released);
    /* Start on Bluetooth, lose the link, retain the CD sector, then resume. */
    unsigned bt_before=atomic_load(&bt_opens),written_before=atomic_load(&bt_writes);
    atomic_store(&read_fail_once,true);
    assert(port.start(port.context,RADIO_CD,0,7,0));
    for(unsigned i=0;i<500 && atomic_load(&bt_writes)<written_before+5;++i) usleep(5000);
    assert(atomic_load(&bt_writes)>=written_before+5 && cd.bt_mode && !pins[BOARD_AMP_POWER]);
    assert(atomic_load(&transient_failures)==1);
    bt_output_publish(NULL);
    for(unsigned i=0;i<900 && bt_output_state()!=AUDIO_OUTPUT_INTERNAL;++i) usleep(5000);
    assert(cd.session.output.fd<0 && bt_output_state()==AUDIO_OUTPUT_INTERNAL && pins[BOARD_AMP_POWER]);
    bt_output_publish("F0:D3:1F:3D:29:F7");
    for(unsigned i=0;i<500 && atomic_load(&bt_opens)<bt_before+2;++i) usleep(5000);
    assert(atomic_load(&bt_opens)>=bt_before+2);
    assert(!port.stop(port.context,8));
    released=false;
    for(unsigned i=0;i<500 && !released;++i) {
        audio_result_t result;
        if(port.poll(port.context,0,&result) && result.event==AUDIO_RELEASED) released=true;
        usleep(5000);
    }
    assert(released && atomic_load(&bt_closes)==atomic_load(&bt_opens));
    bt_output_publish("F0:D3:1F:3D:29:F7"); fail_bt_open=true;
    assert(port.start(port.context,RADIO_CD,0,9,0));
    bool failed=false;
    for(unsigned i=0;i<500 && !failed;++i) {
        audio_result_t result;
        if(port.poll(port.context,0,&result) && result.event==AUDIO_FAILED) failed=true;
        usleep(5000);
    }
    assert(failed && !pins[BOARD_AMP_POWER] && !pins[BOARD_AMP_UNMUTE]);
    assert(!port.stop(port.context,10));
    released=false;
    for(unsigned i=0;i<500 && !released;++i) {
        audio_result_t result;
        if(port.poll(port.context,0,&result) && result.event==AUDIO_RELEASED) released=true;
        usleep(5000);
    }
    assert(released); fail_bt_open=false;
    bt_output_publish(NULL);
    /* CD and Web share one player and must release the CD worker, PCM and
     * speaker route before the Web adapter starts. */
    web_station_t station={.url=argv[1],.codec="MP3",.id="fixture"};
    web_catalog_t catalog={.stations=&station,.count=1};
    web_audio_t web;
    player_t player;
    player_init(&player,web_audio_port(&web,port,&catalog,NULL));
    assert(player_request(&player,RADIO_CD,0,now_ms()));
    wait_player(&player,PLAYER_PLAYING);
    unsigned closed_before=pcm_closes;
    assert(player_request(&player,RADIO_WEB,0,now_ms()));
    wait_player(&player,PLAYER_PLAYING);
    assert(pcm_closes>closed_before && atomic_load(&web_pcm_writes)>0 &&
           atomic_load(&web.web.phase)==WEB_LISTENING);
    assert(player_request(&player,RADIO_CD,0,now_ms()));
    wait_player(&player,PLAYER_PLAYING);
    assert(!web.web.running && web.web.safe && !web.selected &&
           atomic_load(&web_pcm_opens)==atomic_load(&web_pcm_closes));
    player_stop(&player,now_ms());
    wait_player(&player,PLAYER_STOPPED);
    assert(pcm_opens==pcm_closes && !pins[BOARD_AMP_POWER]);
    assert(cd_audio_command(&cd,CD_CMD_EJECT));
    wait_state(&cd,CD_ABSENT);
    assert(cd_audio_close(&cd));
    assert(pins[BOARD_DVD_POWER]==0);
    puts("CD_AUDIO_TEST_PASS absent TOC 12 sectors S16_LE -12dB, real CD/Web adapters and loopback HTTP decoder, release eject safe");
    return 0;
}
