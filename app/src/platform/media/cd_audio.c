#define _GNU_SOURCE
#include "src/services/media/pcm_equalizer.h"
#include "src/platform/audio/eq_settings.h"
#include "src/platform/audio/local_output.h"
#include "src/platform/tuner/fm_mixer.h"
#include "src/platform/media/cd_audio.h"
#include "src/platform/media/local_video.h"
#include "src/services/media/music_clip.h"
#include "src/platform/workers/thread_reap.h"
#include "src/platform/linux/board_port.h"
#include <tinyalsa/asoundlib.h>
#include <errno.h>
#include <fcntl.h>
#include <linux/cdrom.h>
#include <limits.h>
#include <spawn.h>
#include <signal.h>
#include <sys/wait.h>
extern char **environ;
#include <scsi/sg.h>
#include <stdio.h>
#include <string.h>
#include <sys/ioctl.h>
#include <time.h>
#include <unistd.h>

static void sleep_ms(unsigned n)
{ struct timespec t={n/1000,(long)(n%1000)*1000000}; nanosleep(&t,NULL); }
static uint32_t ticks(void)
{ struct timespec t; clock_gettime(CLOCK_MONOTONIC,&t); return (uint32_t)((uint64_t)t.tv_sec*1000+t.tv_nsec/1000000); }
static void publish(cd_audio_t *c,cd_state_t state)
{
    pthread_mutex_lock(&c->lock);
    c->snapshot.state=state;
    if(state==CD_READING || state==CD_ABSENT || state==CD_EJECTING) {
        c->snapshot.disc_generation=atomic_fetch_add(&c->disc_generation,1)+1;
        c->snapshot.dvd_title=0;
    }
    if(state==CD_ABSENT || state==CD_READING || state==CD_ERROR || state==CD_WAITING || state==CD_REARMING) { c->snapshot.count=0; c->snapshot.track=0;
        c->snapshot.elapsed=0; c->snapshot.duration=0; }
    c->snapshot.repeat=c->repeat; c->snapshot.shuffle=c->shuffle;
    ++c->snapshot.revision;
    pthread_mutex_unlock(&c->lock);
    fprintf(stderr,"CD_STATE state=%u ms=%u\n",state,ticks());
}
static bool pin(board_control_t p,unsigned value)
{
    if(!board_request(p,value)) return false;
    for(unsigned i=0;i<100;++i) { unsigned actual; if(board_read(p,&actual) && actual==value) return true; sleep_ms(5); }
    return false;
}
static bool safe_audio(void)
{
    bool ok=pin(BOARD_AMP_UNMUTE,0);
    if(!pin(BOARD_AMP_FAULT,1)) ok=false;
    if(!pin(BOARD_AMP_POWER,0)) ok=false;
    if(!pin(BOARD_SPEAKER_L,0)) ok=false;
    if(!pin(BOARD_SPEAKER_R,0)) ok=false;
    return ok;
}
static bool wait_cancel(cd_audio_t *c,unsigned delay)
{
    uint32_t began=ticks();
    while(ticks()-began<delay) { if(atomic_load(&c->cancel)) return false; sleep_ms(10); }
    return !atomic_load(&c->cancel);
}
static bool mix(cd_audio_t *c,const char *name,unsigned count,int value)
{
    struct mixer_ctl *ctl=c->mixer?mixer_get_ctl_by_name(c->mixer,name):NULL;
    if(!ctl || mixer_ctl_get_num_values(ctl)!=count) return false;
    bool ok=true;
    for(unsigned i=0;i<count;++i) if(mixer_ctl_set_value(ctl,i,value)) ok=false;
    for(unsigned i=0;i<count;++i) if(mixer_ctl_get_value(ctl,i)!=value) ok=false;
    return ok;
}
static bool cd_pcm_close(cd_audio_t *c)
{
    bool ok=true;
    if(c->sink) { (void)pcm_stop(c->sink); if(pcm_close(c->sink)) ok=false; c->sink=NULL; }
    if(c->mixer) {
        fm_mixer_t mixer={c->mixer};
        if(c->endpoint==OUTPUT_JACK && !fm_mixer_headphones(&mixer,false,false)) ok=false;
        if(!mix(c,"Speaker Volume",2,0)) ok=false;
        if(!mix(c,"Speaker Switch",2,0)) ok=false;
        if(!mix(c,"Left SPK Mixer Left DAC Switch",1,0)) ok=false;
        if(!mix(c,"Right SPK Mixer Right DAC Switch",1,0)) ok=false;
        mixer_close(c->mixer); c->mixer=NULL;
    }
    return ok;
}
static bool cd_pcm_open(cd_audio_t *c)
{
    c->mixer=mixer_open(0); if(!c->mixer) return false;
    if(!mix(c,"Speaker Switch",2,0) || !mix(c,"Headphone Switch",2,0) || !mix(c,"Speaker Volume",2,0) ||
       !mix(c,"Left SPK Mixer INB1 Switch",1,0) || !mix(c,"Right SPK Mixer INB2 Switch",1,0)) return false;
    /* CD-DA reads arrive through a USB bridge. Hold enough PCM for short
     * command-latency spikes before starting playback. */
    struct pcm_config cfg={.channels=2,.rate=44100,.period_size=588,.period_count=16,
        .format=PCM_FORMAT_S16_LE,.start_threshold=4704,.stop_threshold=9408};
    c->sink=pcm_open(0,0,PCM_OUT,&cfg);
    if(!c->sink || !pcm_is_ready(c->sink)) return false;
    fm_mixer_t mixer={c->mixer};
    if(c->endpoint==OUTPUT_JACK) return fm_mixer_headphones(&mixer,true,false);
    return mix(c,"Left SPK Mixer Left DAC Switch",1,1) &&
        mix(c,"Right SPK Mixer Right DAC Switch",1,1);
}
static int lba(const struct cdrom_tocentry *entry)
{ const struct cdrom_msf0 *m=&entry->cdte_addr.msf; return ((int)m->minute*60+m->second)*75+m->frame-150; }
static bool scsi_field_matches(const char *path,const char *expected)
{
    FILE *file=fopen(path,"r");
    if(!file) return false;
    char value[64]={0};
    bool read_ok=fgets(value,sizeof(value),file)!=NULL;
    fclose(file);
    size_t len=strlen(value);
    while(len && (value[len-1]==' ' || value[len-1]=='\n')) value[--len]=0;
    return read_ok && !strcmp(value,expected);
}
static bool open_drive(cd_audio_t *c)
{
    if(c->fd>=0) return true;
    unsigned level;
    if(scsi_field_matches("/sys/block/sr0/device/vendor","PIONEER") &&
       scsi_field_matches("/sys/block/sr0/device/model","DVD-RW  DVR-K06") &&
       scsi_field_matches("/sys/block/sr0/device/rev","Q609") &&
       board_read(BOARD_DVD_POWER,&level) && level==0) {
        /* This drive has accepted media and returned CD-DA with DVD_EN low. */
        c->fd=open("/dev/sr0",O_RDONLY|O_NONBLOCK|O_CLOEXEC);
        if(c->fd<0) {
            fprintf(stderr,"CD_OPEN phase=device ok=0 errno=%d ms=%u\n",errno,ticks());
            return false;
        }
        c->identified_while_not_ready=false;
        c->pioneer_low=true;
        fprintf(stderr,"CD_DRIVE_OPEN ms=%u pioneer_q609=1 dvd_en=0\n",ticks());
        return true;
    }
    c->pioneer_low=false;
    if(!pin(BOARD_DVD_POWER,1)) {
        fprintf(stderr,"CD_OPEN phase=power ok=0 ms=%u\n",ticks()); errno=EIO; return false;
    }
    /* Match optical-probe.sh: the bridge can enumerate before J8 is enabled.
     * Leave the drive alone for five seconds on acquisition, once per fd. */
    uint32_t enabled=ticks();
    fprintf(stderr,"CD_POWER_ENABLE ms=%u readback=1\n",enabled);
    while(ticks()-enabled<5000) {
        if(atomic_load(&c->cancel) || atomic_load(&c->done)) {
            errno=ECANCELED;
            return false;
        }
        sleep_ms(25);
    }
    c->identified_while_not_ready=false;
    uint32_t began=ticks();
    do {
        if(atomic_load(&c->cancel)) { errno=ECANCELED; return false; }
        c->fd=open("/dev/sr0",O_RDONLY|O_NONBLOCK|O_CLOEXEC);
        if(c->fd>=0) {
            fprintf(stderr,"CD_DRIVE_OPEN ms=%u since_enable_ms=%u\n",ticks(),ticks()-enabled);
            return true;
        }
        if(ticks()-began>=10000) break;
        sleep_ms(100);
    } while(true);
    fprintf(stderr,"CD_OPEN phase=device ok=0 errno=%d ms=%u\n",errno,ticks());
    return false;
}
/* sr can report TRAY_OPEN for several SCSI conditions. Sample the
 * drive itself on the existing fd, without issuing a load or eject. */
static void log_tray_status(int fd)
{
    unsigned char tur[6]={0}, sense[32]={0};
    sg_io_hdr_t io={.interface_id='S', .cmdp=tur, .cmd_len=sizeof(tur),
        .dxfer_direction=SG_DXFER_NONE, .sbp=sense, .mx_sb_len=sizeof(sense),
        .timeout=1000};
    int rc=ioctl(fd,SG_IO,&io);
    char raw[2*sizeof(sense)+1]={0};
    for(unsigned i=0;i<io.sb_len_wr && i<sizeof(sense);++i)
        snprintf(raw+2*i,3,"%02x",sense[i]);
    fprintf(stderr,"CD_TRAY_SAMPLE ms=%u rc=%d errno=%d scsi=%u host=%u driver=%u sense=%s\n",
        ticks(),rc,rc<0?errno:0,io.status,io.host_status,io.driver_status,raw);
}
/* MMC READ TOC format 5. Block zero is the primary language.
 * Bound the optional transfer and ignore unsupported double-byte packs. */
static void read_track_titles(int fd,cd_snapshot_t *disc)
{
    unsigned char data[4+256*18]={0};
    struct cdrom_generic_command packet={0};
    packet.cmd[0]=GPCMD_READ_TOC_PMA_ATIP;
    packet.cmd[2]=5;
    packet.cmd[7]=sizeof(data)>>8;
    packet.cmd[8]=sizeof(data)&255;
    packet.buffer=data; packet.buflen=sizeof(data);
    packet.data_direction=CGC_DATA_READ; packet.quiet=1; packet.timeout=1000;
    if(ioctl(fd,CDROM_SEND_PACKET,&packet)<0) return;
    size_t end=2u+((unsigned)data[0]<<8)+data[1];
    if(end>sizeof(data)) end=sizeof(data);
    for(size_t pos=4;pos+18<=end;pos+=18) {
        const unsigned char *pack=data+pos;
        if(pack[0]!=0x80 || (pack[3]&0xf0)) continue;
        unsigned track=pack[1];
        for(unsigned i=4;i<16;++i) {
            unsigned ch=pack[i];
            if(!ch) { ++track; continue; }
            if(track<disc->first || track>disc->last || ch<32) {
                if(ch==9 && track>disc->first && track<=disc->last && !disc->titles[track-disc->first][0])
                    memcpy(disc->titles[track-disc->first],disc->titles[track-disc->first-1],sizeof(disc->titles[0]));
                continue;
            }
            char *title=disc->titles[track-disc->first];
            size_t len=strlen(title);
            if(len+(ch<128?1u:2u)>=sizeof(disc->titles[0])) continue;
            if(ch>=128) { title[len++]=(char)(0xc0|(ch>>6)); ch=0x80|(ch&63); }
            title[len++]=(char)ch; title[len]=0;
        }
    }
}
static void *metadata_worker(void *context)
{
    cd_audio_t *c=context;
    cd_snapshot_t info={.first=c->metadata_first,.last=c->metadata_last};
    read_track_titles(c->metadata_fd,&info);
    close(c->metadata_fd);
    pthread_mutex_lock(&c->lock);
    if(atomic_load(&c->disc_generation)==c->metadata_generation && !atomic_load(&c->done)) {
        memcpy(c->snapshot.titles,info.titles,sizeof(info.titles)); ++c->snapshot.revision;
    }
    pthread_mutex_unlock(&c->lock);
    return NULL;
}
static void request_metadata(cd_audio_t *c,const cd_snapshot_t *disc)
{
    if(c->metadata_running) pthread_join(c->metadata_thread,NULL);
    c->metadata_running=false;
    c->metadata_fd=fcntl(c->fd,F_DUPFD_CLOEXEC,3);
    if(c->metadata_fd<0) return;
    c->metadata_generation=atomic_load(&c->disc_generation);
    c->metadata_first=disc->first; c->metadata_last=disc->last;
    c->metadata_running=pthread_create(&c->metadata_thread,NULL,metadata_worker,c)==0;
    if(!c->metadata_running) close(c->metadata_fd);
}
static unsigned dvd_main_title(cd_audio_t *c,unsigned generation)
{
    posix_spawn_file_actions_t actions;
    if(posix_spawn_file_actions_init(&actions)) return LOCAL_VIDEO_SETUP_FAILED;
    char *args[]={"radio4g-ui","--local-video","198","0","-1",NULL};
    pid_t child;
    bool ok=!posix_spawn_file_actions_adddup2(&actions,c->fd,198) &&
        !posix_spawn(&child,"/proc/self/exe",&actions,NULL,args,environ);
    posix_spawn_file_actions_destroy(&actions);
    if(!ok) return LOCAL_VIDEO_SETUP_FAILED;
    uint32_t began=ticks();
    while(!atomic_load(&c->cancel) && !atomic_load(&c->done) && atomic_load(&c->probe_generation)==generation && ticks()-began<45000) {
        int status; pid_t rc=waitpid(child,&status,WNOHANG);
        if(rc==child) {
            return WIFEXITED(status)?(unsigned)WEXITSTATUS(status):LOCAL_VIDEO_SETUP_FAILED;
        }
        if(rc<0 && errno!=EINTR) return LOCAL_VIDEO_SETUP_FAILED;
        sleep_ms(10);
    }
    kill(child,SIGKILL);
    while(waitpid(child,NULL,0)<0 && errno==EINTR) {}
    return LOCAL_VIDEO_SETUP_FAILED;
}
static bool toc(cd_audio_t *c,bool *media_wait,unsigned generation)
{
    if(media_wait) *media_wait=false;
    publish(c,CD_READING);
    /* Keep the powered drive and descriptor across absent-media polls. A
     * slot-loading drive must have time to accept media between refreshes. */
    if(!open_drive(c)) { publish(c,CD_DRIVE_ERROR); return false; }
    int status=ioctl(c->fd,CDROM_DRIVE_STATUS,CDSL_CURRENT);
    uint32_t ready_at=ticks();
    fprintf(stderr,"CD_MEDIA_PROBE phase=drive ms=%u status=%d errno=%d generation=%u\n",
            ready_at,status,status<0?errno:0,generation);
    if(status==CDS_DRIVE_NOT_READY && !c->identified_while_not_ready &&
       !atomic_load(&c->cancel) && !atomic_load(&c->done)) {
        c->identified_while_not_ready=true;
        int type=ioctl(c->fd,CDROM_DISC_STATUS,0);
        int error=type<0?errno:0;
        fprintf(stderr,"CD_EARLY_IDENTIFY type=%d errno=%d elapsed_ms=%u\n",
                type,error,ticks()-ready_at);
        if(!atomic_load(&c->cancel) && !atomic_load(&c->done))
            status=ioctl(c->fd,CDROM_DRIVE_STATUS,CDSL_CURRENT);
    }
    while(status==CDS_DRIVE_NOT_READY && ticks()-ready_at<10000 && !atomic_load(&c->cancel) && !atomic_load(&c->done)) {
        sleep_ms(200);
        if(atomic_load(&c->cancel) || atomic_load(&c->done)) break;
        status=ioctl(c->fd,CDROM_DRIVE_STATUS,CDSL_CURRENT);
    }
    if(atomic_load(&c->cancel) || atomic_load(&c->done)) return false;
    if(status!=CDS_DRIVE_NOT_READY) c->identified_while_not_ready=false;
    if(status!=CDS_DISC_OK) {
        fprintf(stderr,"CD_TOC_FAILED phase=drive_status status=%d errno=%d\n",status,status<0?errno:0);
        /* A bounded readiness wait is not a transport fault. Do not restart
         * a slot-loading drive's spin-up by cutting its power on deadline.
         * Publish a distinct wait state so a later visible refresh can recover;
         * Stop/cancel and actual ioctl/TOC errors retain their cleanup path. */
        if(media_wait && !atomic_load(&c->cancel))
            *media_wait=status==CDS_NO_DISC || status==CDS_TRAY_OPEN || status==CDS_DRIVE_NOT_READY;
        if(status==CDS_TRAY_OPEN && media_wait && *media_wait) log_tray_status(c->fd);
        if(media_wait && *media_wait)
            fprintf(stderr,"CD_MEDIA_WAIT status=%d power_retained=1\n",status);
        publish(c,status==CDS_NO_DISC || status==CDS_TRAY_OPEN?CD_ABSENT:
            status==CDS_DRIVE_NOT_READY && !atomic_load(&c->cancel)?CD_WAITING:CD_ERROR);
        return false;
    }
    int disc=ioctl(c->fd,CDROM_DISC_STATUS,0);
    fprintf(stderr,"CD_MEDIA_PROBE phase=disc ms=%u status=%d errno=%d generation=%u\n",
            ticks(),disc,disc<0?errno:0,generation);
    if(disc==CDS_NO_DISC && media_wait && !atomic_load(&c->cancel)) {
        *media_wait=true;
        fprintf(stderr,"CD_MEDIA_WAIT phase=disc_status status=%d power_retained=1\n",disc);
        publish(c,CD_ABSENT);
        return false;
    }
    if(disc==CDS_DATA_1 || disc==CDS_DATA_2 || disc==CDS_XA_2_1 || disc==CDS_XA_2_2) {
        fprintf(stderr,"CD_DVD_PROBE phase=start ms=%u type=%d generation=%u\n",ticks(),disc,generation);
        publish(c,CD_DVD_OPENING);
        unsigned result=dvd_main_title(c,generation);
        if(atomic_load(&c->probe_generation)!=generation || atomic_load(&c->cancel) || atomic_load(&c->done))
            goto dvd_cancelled;
        int presence=ioctl(c->fd,CDROM_DRIVE_STATUS,CDSL_CURRENT);
        int error=presence<0?errno:0;
        fprintf(stderr,"CD_DVD_PROBE phase=end ms=%u result=%u status=%d errno=%d generation=%u\n",
                ticks(),result,presence,error,generation);
        if(presence==CDS_TRAY_OPEN || presence==CDS_NO_DISC) {
            if(media_wait) *media_wait=true;
            publish(c,CD_ABSENT); return false;
        }
        if(presence==CDS_DRIVE_NOT_READY) {
            if(media_wait) *media_wait=true;
            publish(c,CD_WAITING); return false;
        }
        if(presence!=CDS_DISC_OK) { publish(c,CD_DRIVE_ERROR); return false; }
        if(atomic_load(&c->probe_generation)!=generation || atomic_load(&c->cancel) || atomic_load(&c->done))
            goto dvd_cancelled;
        if(result>100 && result<=199) {
            pthread_mutex_lock(&c->lock);
            c->snapshot.dvd_title=result-100; c->snapshot.state=CD_DVD_READY;
            ++c->snapshot.revision;
            pthread_mutex_unlock(&c->lock);
            return true;
        }
        if(media_wait) *media_wait=true;
        publish(c,result==LOCAL_VIDEO_RUNTIME_MISSING?CD_DVD_RUNTIME_ERROR:CD_DVD_READ_ERROR);
        return false;
dvd_cancelled:
        /* A pending Eject takes the current descriptor after the probe exits. */
        pthread_mutex_lock(&c->lock);
        if(media_wait && c->command_pending && c->command==CD_CMD_EJECT &&
           !atomic_load(&c->cancel) && !atomic_load(&c->done)) *media_wait=true;
        pthread_mutex_unlock(&c->lock);
        fprintf(stderr,"CD_DVD_PROBE phase=cancel ms=%u generation=%u\n",ticks(),generation);
        publish(c,CD_DVD_CANCELLED);
        return false;
    }
    if(disc!=CDS_AUDIO) {
        if(disc>=0 && media_wait) *media_wait=true;
        fprintf(stderr,"CD_TOC_FAILED phase=disc_status status=%d errno=%d\n",disc,disc<0?errno:0);
        publish(c,CD_ERROR); return false;
    }
    struct cdrom_tochdr hdr;
    int header_rc=ioctl(c->fd,CDROMREADTOCHDR,&hdr);
    if(header_rc<0 || hdr.cdth_trk0<1 || hdr.cdth_trk1<hdr.cdth_trk0 ||
       hdr.cdth_trk1-hdr.cdth_trk0+1>CD_MAX_TRACKS) {
        fprintf(stderr,"CD_TOC_FAILED phase=header rc=%d errno=%d\n",header_rc,header_rc<0?errno:0);
        publish(c,CD_ERROR); return false;
    }
    cd_snapshot_t next={.state=CD_READY,.safe=cd_audio_snapshot(c).safe};
    int previous=-1;
    for(unsigned track=hdr.cdth_trk0;track<=(unsigned)hdr.cdth_trk1+1;++track) {
        struct cdrom_tocentry entry={.cdte_track=track>hdr.cdth_trk1?CDROM_LEADOUT:track,.cdte_format=CDROM_MSF};
        if(atomic_load(&c->cancel)) { publish(c,CD_ERROR); return false; }
        if(ioctl(c->fd,CDROMREADTOCENTRY,&entry)<0) {
            fprintf(stderr,"CD_TOC_FAILED phase=entry track=%u errno=%d\n",track,errno);
            publish(c,CD_ERROR); return false;
        }
        int current=lba(&entry);
        if(current<0) { publish(c,CD_ERROR); return false; }
        if(previous>=0) {
            unsigned i=track-hdr.cdth_trk0-1;
            if(current<=previous) { publish(c,CD_ERROR); return false; }
            c->end_lba[i]=current; next.durations[i]=(unsigned)(current-previous)/75;
        }
        if(track<=hdr.cdth_trk1) {
            if(entry.cdte_ctrl&CDROM_DATA_TRACK) { publish(c,CD_ERROR); return false; }
            c->start_lba[track-hdr.cdth_trk0]=current;
            next.tracks[track-hdr.cdth_trk0]=track;
        }
        previous=current;
    }
    next.first=hdr.cdth_trk0; next.last=hdr.cdth_trk1;
    next.count=hdr.cdth_trk1-hdr.cdth_trk0+1;
    pthread_mutex_lock(&c->lock);
    next.revision=c->snapshot.revision+1; c->snapshot=next;
    pthread_mutex_unlock(&c->lock);
    request_metadata(c,&next);
    fprintf(stderr,"CD_TOC first=%u last=%u count=%u\n",next.first,next.last,next.count);
    return true;
}
static bool cd_volume(cd_audio_t *c,unsigned percent,bool muted)
{
    fm_mixer_t mixer={c->mixer};
    return fm_mixer_local_volume(&mixer,c->endpoint,percent,muted);
}
static bool cd_enable_output(cd_audio_t *c)
{
    if(atomic_load(&c->cancel) || !cd_volume(c,atomic_load(&c->volume),atomic_load(&c->muted)))
        return false;
    return c->endpoint==OUTPUT_JACK || (!atomic_load(&c->cancel) && pin(BOARD_AMP_UNMUTE,1));
}
static bool cd_open_bluetooth(cd_audio_t *c,const char address[18])
{
    c->endpoint=OUTPUT_BLUETOOTH;
    c->bt_mode=true;
    bt_output_lock_target(address);
    bt_output_set_state(AUDIO_OUTPUT_BT_WAIT);
    if(!audio_session_open_bt(&c->session,address,48000)) return false;
    bt_output_set_state(AUDIO_OUTPUT_BT_ACTIVE);
    return true;
}

static bool route(cd_audio_t *c)
{
    if(!safe_audio()) return false;
    char address[18];
    c->endpoint=output_requested(bt_output_target(address));
    if(c->endpoint==OUTPUT_BLUETOOTH) return cd_open_bluetooth(c,address);
    if(!output_relays(c->endpoint,pin)) return false;
    c->bt_mode=false;
    bt_output_lock_target(NULL);
    if(!cd_pcm_open(c)) return false;
    if(c->endpoint==OUTPUT_JACK) {
        if(!cd_enable_output(c)) return false;
        bt_output_set_state(AUDIO_OUTPUT_JACK); return true;
    }
    if(!pin(BOARD_AMP_POWER,1) || !wait_cancel(c,2000) ||
       !pin(BOARD_AMP_FAULT,0) || !wait_cancel(c,1000)) return false;
    if(output_requested(bt_output_target(address))==OUTPUT_BLUETOOTH) {
        if(!safe_audio() || !cd_pcm_close(c)) return false;
        return cd_open_bluetooth(c,address);
    }
    if(!cd_enable_output(c)) return false;
    bt_output_set_state(output_state_for(c->endpoint));
    return true;
}
static void cleanup(cd_audio_t *c,bool opened)
{
    bool safe=safe_audio();
    if(!audio_session_close_bt(&c->session)) safe=false;
    if((opened || c->sink || c->mixer) && !cd_pcm_close(c)) safe=false;
    c->bt_mode=false;
    bt_output_set_state(AUDIO_OUTPUT_NONE);
    pthread_mutex_lock(&c->lock);
    c->active=false; c->started=false; c->snapshot.safe=safe;
    if(c->snapshot.state==CD_PLAYING || c->snapshot.state==CD_PAUSED) c->snapshot.state=CD_READY;
    ++c->snapshot.revision;
    pthread_mutex_unlock(&c->lock);
    fprintf(stderr,"CD_CLEANUP safe=%u\n",safe);
}
static void order_prepare(cd_audio_t *c,unsigned count,unsigned first)
{
    c->order_pos=0;
    if(!c->shuffle) {
        c->order_count=count-first;
        for(unsigned i=0;i<c->order_count;++i) c->order[i]=first+i;
        return;
    }
    c->order_count=count;
    for(unsigned i=0;i<count;++i) c->order[i]=i;
    c->order[first]=c->order[0]; c->order[0]=first;
    if(c->shuffle) {
        uint32_t seed=ticks()|1;
        for(unsigned i=count;i>2;--i) {
            seed^=seed<<13; seed^=seed>>17; seed^=seed<<5;
            unsigned j=1+seed%(i-1), temp=c->order[i-1];
            c->order[i-1]=c->order[j]; c->order[j]=temp;
        }
    }
}
static void *worker(void *arg)
{
    cd_audio_t *c=arg; bool opened=false;
    enum { CD_READ_BATCH=8 };

    _Alignas(int16_t) unsigned char read_buffer[CD_READ_BATCH*CD_FRAMESIZE_RAW];
    int16_t bt_data[640*2];
    int16_t clip_data[CD_FRAMESIZE_RAW/sizeof(int16_t)];
    unsigned pending=0,buffered=0,buffer_index=0;
    bool batch_supported=true;
    unsigned old_volume=101; bool old_mute=false,volume_retry=false;
    c->fd=-1;
    uint32_t rearm_started=0;
    bool rearming=false;
    while(!atomic_load(&c->done)) {
        cd_command_t command=CD_CMD_REFRESH; bool has=false;
        pthread_mutex_lock(&c->lock);
        if(c->command_pending) { command=c->command; c->command_pending=false; has=true; }
        unsigned generation=c->refresh_generation;
        bool active=c->active, stopping=c->stopping;
        pthread_mutex_unlock(&c->lock);
        if(has) fprintf(stderr,"CD_ACTION command=%u\n",command);
        if(stopping || atomic_load(&c->cancel)) {
            audio_pipeline_reset(&c->session);
            cleanup(c,opened); opened=false; pending=0; buffered=0;
            pthread_mutex_lock(&c->lock); c->stopping=false; c->selected=false; c->releasing=true; pthread_mutex_unlock(&c->lock);
            atomic_store(&c->cancel,false);
            continue;
        }
        if(rearming) {
            if(ticks()-rearm_started<CD_PIONEER_REARM_MS) {
                sleep_ms(20);
                continue;
            }
            rearming=false;
            fprintf(stderr,"CD_REARM_COMPLETE ms=%u\n",ticks());
            publish(c,CD_ABSENT);
        }
        if(has && command==CD_CMD_CHECK_DISC) {
            int status=c->fd<0?CDS_NO_INFO:ioctl(c->fd,CDROM_DRIVE_STATUS,CDSL_CURRENT);
            if(status==CDS_NO_DISC || status==CDS_TRAY_OPEN) publish(c,CD_ABSENT);
        } else if(has && command==CD_CMD_REFRESH) {
            bool media_wait=false;
            if(!toc(c,&media_wait,generation) && !media_wait) {
                if(c->fd>=0) { close(c->fd); c->fd=-1; }
                bool released=pin(BOARD_DVD_POWER,0);
                fprintf(stderr,"CD_POWER_RELEASE ms=%u readback_ok=%u\n",ticks(),released);
            }
        } else if(has && command==CD_CMD_EJECT) {
            publish(c,CD_EJECTING);
            if(opened) { cleanup(c,true); opened=false; pending=0; buffered=0; }
            bool drive=open_drive(c);
            if(drive) (void)ioctl(c->fd,CDROM_LOCKDOOR,0);
            if(drive) fprintf(stderr,"CD_EJECT_REQUEST ms=%u\n",ticks());
            if(drive && ioctl(c->fd,CDROMEJECT,0)==0) {
                c->identified_while_not_ready=false;
                fprintf(stderr,"CD_EJECT ok=1\n");
                if(c->pioneer_low) {
                    rearm_started=ticks();
                    rearming=true;
                    fprintf(stderr,"CD_REARM_BEGIN ms=%u wait_ms=%u\n",
                            rearm_started,CD_PIONEER_REARM_MS);
                    publish(c,CD_REARMING);
                } else publish(c,CD_ABSENT);
            } else { fprintf(stderr,"CD_EJECT ok=0 errno=%d\n",errno); publish(c,CD_ERROR); }
        } else if(has && command==CD_CMD_PAUSE && opened && !c->pause) {
            if(c->bt_mode ? !audio_session_close_bt(&c->session) :
               (!pin(BOARD_AMP_UNMUTE,0) || pcm_stop(c->sink))) {
                cleanup(c,true); opened=false;
                pthread_mutex_lock(&c->lock); c->failed=true; pthread_mutex_unlock(&c->lock);
            } else c->pause=true;
        } else if(has && command==CD_CMD_RESUME && opened && c->pause) {
            old_volume=101;
            if(!c->bt_mode && (pcm_prepare(c->sink) || !cd_enable_output(c))) {
                cleanup(c,true); opened=false;
                pthread_mutex_lock(&c->lock); c->failed=true; pthread_mutex_unlock(&c->lock);
            } else c->pause=false;
        }
        else if(has && command==CD_CMD_REPEAT) { c->repeat=!c->repeat; publish(c,c->snapshot.state); }
        else if(has && command==CD_CMD_SHUFFLE) {
            c->shuffle=!c->shuffle;
            cd_snapshot_t s=cd_audio_snapshot(c);
            if(s.count && opened) order_prepare(c,s.count,c->cursor);
            publish(c,c->snapshot.state);
        }
        else if(has && (command==CD_CMD_PREVIOUS || command==CD_CMD_NEXT ||
                        command==CD_CMD_SEEK_BACK || command==CD_CMD_SEEK_FORWARD)) {
            if(command==CD_CMD_PREVIOUS && c->order_pos) { --c->order_pos; c->cursor=c->order[c->order_pos]; c->sector=c->start_lba[c->cursor]; }
            if(command==CD_CMD_NEXT && c->order_pos+1<c->order_count) { ++c->order_pos; c->cursor=c->order[c->order_pos]; c->sector=c->start_lba[c->cursor]; }
            if(command==CD_CMD_SEEK_BACK) { unsigned lower=(unsigned)c->start_lba[c->cursor]; c->sector=c->sector<lower+750?lower:c->sector-750; }
            if(command==CD_CMD_SEEK_FORWARD) { unsigned upper=(unsigned)c->end_lba[c->cursor]-1; c->sector=c->sector+750>upper?upper:c->sector+750; }
            old_volume=101;
            if(opened && !c->bt_mode && (!pin(BOARD_AMP_UNMUTE,0) || pcm_stop(c->sink) ||
                          pcm_prepare(c->sink) || (!c->pause && !cd_enable_output(c)))) {
                cleanup(c,true); opened=false;
                pthread_mutex_lock(&c->lock); c->failed=true; pthread_mutex_unlock(&c->lock);
            }
            if(opened && c->bt_mode && !audio_session_close_bt(&c->session)) {
                cleanup(c,true); opened=false;
                pthread_mutex_lock(&c->lock); c->failed=true; pthread_mutex_unlock(&c->lock);
            }
            pending=0; buffered=0;
        }
        if(active && !opened) {
            cd_snapshot_t s=cd_audio_snapshot(c);
            if(s.state!=CD_READY && !toc(c,NULL,atomic_load(&c->probe_generation))) { pthread_mutex_lock(&c->lock); c->failed=true; c->active=false; pthread_mutex_unlock(&c->lock); continue; }
            s=cd_audio_snapshot(c);
            if(c->item>=s.count) { pthread_mutex_lock(&c->lock); c->failed=true; c->active=false; pthread_mutex_unlock(&c->lock); continue; }
            order_prepare(c,s.count,c->item);
            c->cursor=c->item; c->sector=c->start_lba[c->cursor];
            audio_pipeline_reset(&c->session);
            old_volume=101; volume_retry=false;
            if(!route(c)) { cleanup(c,true); pthread_mutex_lock(&c->lock); c->failed=true; pthread_mutex_unlock(&c->lock); continue; }
            opened=true;
            pthread_mutex_lock(&c->lock); c->started=true; pthread_mutex_unlock(&c->lock);
            fprintf(stderr,"CD_PLAY track=%u start_lba=%u format=44100/S16_LE/stereo attenuation_db=-12 output=%s\n",
                s.tracks[c->cursor],c->sector,c->bt_mode?"bluetooth":"internal");
            publish(c,CD_PLAYING);
        }
        if(opened) {
            char address[18]; bool linked=bt_output_target(address);
            if(output_requested(linked)!=c->endpoint && !c->pause) {
                bool safe=safe_audio();
                if(!audio_session_close_bt(&c->session)) safe=false;
                if(!cd_pcm_close(c)) safe=false;
                pending=buffered=0;
                audio_pipeline_reset(&c->session);
                old_volume=101; volume_retry=false;
                if(!safe || !route(c)) {
                    cleanup(c,true); opened=false;
                    pthread_mutex_lock(&c->lock); c->failed=true; pthread_mutex_unlock(&c->lock); continue;
                }
            }
            if(c->pause) { if(c->snapshot.state!=CD_PAUSED) publish(c,CD_PAUSED); sleep_ms(20); continue; }
            if(c->bt_mode) {
                if(c->session.output.fd>=0 && (!linked || strcmp(c->session.output.address,address))) {
                    if(!audio_session_close_bt(&c->session)) {
                        cleanup(c,true); opened=false;
                        pthread_mutex_lock(&c->lock); c->failed=true; pthread_mutex_unlock(&c->lock); continue;
                    }
                    pending=0; buffered=0;
                    bt_output_set_state(AUDIO_OUTPUT_BT_WAIT);
                    fprintf(stderr,"CD_OUTPUT bluetooth waiting_link=1 sector=%u\n",c->sector);
                }
                if(!linked) { sleep_ms(20); continue; }
                if(c->session.output.fd<0 && !audio_session_open_bt(&c->session,address,48000)) {
                    fprintf(stderr,"CD_OUTPUT bluetooth open_failed=1\n");
                    bt_output_set_state(AUDIO_OUTPUT_BT_ERROR);
                    sleep_ms(500); continue;
                }
                bt_output_set_state(AUDIO_OUTPUT_BT_ACTIVE);
            }
            cd_snapshot_t s=cd_audio_snapshot(c);
            if(s.state==CD_PAUSED) publish(c,CD_PLAYING);
            unsigned volume=atomic_load(&c->volume); bool muted=atomic_load(&c->muted);
            if(volume_retry || volume!=old_volume || muted!=old_mute) {
                if(!c->bt_mode && !cd_volume(c,volume,muted)) {
                    if(!volume_retry) { volume_retry=true; continue; }
                    cleanup(c,true); opened=false;
                    pthread_mutex_lock(&c->lock); c->failed=true; pthread_mutex_unlock(&c->lock); continue;
                }
                volume_retry=false;
                old_volume=volume; old_mute=muted;
            }
            if(c->sector>=(unsigned)c->end_lba[c->cursor]) {
                buffered=0;
                if(c->repeat) {
                    fprintf(stderr,"CD_REPEAT track=%u\n",s.tracks[c->cursor]);
                    c->sector=c->start_lba[c->cursor];
                } else if(c->order_pos+1<c->order_count) c->cursor=c->order[++c->order_pos];
                else {
                    (void)wait_cancel(c,80);
                    fprintf(stderr,"CD_END repeat=0\n"); cleanup(c,true); opened=false;
                    pthread_mutex_lock(&c->lock); c->ended=true; pthread_mutex_unlock(&c->lock);
                    continue;
                }
                if(!c->repeat) c->sector=c->start_lba[c->cursor];
            }
            if(!pending && !buffered) {
                unsigned count=(unsigned)c->end_lba[c->cursor]-c->sector;
                if(count>CD_READ_BATCH) count=CD_READ_BATCH;
                if(!batch_supported && count>1) count=1;
                struct cdrom_read_audio read={.addr_format=CDROM_LBA,.nframes=(int)count,.buf=read_buffer};
                read.addr.lba=c->sector;
                int read_rc=-1, read_errno=0;
                for(unsigned attempt=0;attempt<5 && !atomic_load(&c->cancel);++attempt) {
                    uint32_t began=ticks();
                    read_rc=ioctl(c->fd,CDROMREADAUDIO,&read);
                    uint32_t elapsed=ticks()-began;
                    if(elapsed>25) fprintf(stderr,"CD_READ_SLOW sector=%u count=%u elapsed_ms=%u rc=%d errno=%d\n",
                        c->sector,count,elapsed,read_rc,read_rc<0?errno:0);
                    if(read_rc>=0) {
                        if(attempt) fprintf(stderr,"CD_READ_RETRY sector=%u attempts=%u last_errno=%d\n",
                            c->sector,attempt+1,read_errno);
                        break;
                    }
                    read_errno=errno;
                    /* Some bridges accept only a single CD-DA sector per ioctl. */
                    if(count>1) {
                        batch_supported=false;
                        count=1; read.nframes=1;
                        fprintf(stderr,"CD_READ_BATCH_FALLBACK sector=%u errno=%d\n",c->sector,read_errno);
                        continue;
                    }
                    if(attempt<4) sleep_ms(100);
                }
                if(read_rc<0) {
                    fprintf(stderr,"CD_READ_FAILED sector=%u errno=%d\n",c->sector,read_errno);
                    cleanup(c,true); opened=false;
                    pthread_mutex_lock(&c->lock); c->failed=true; pthread_mutex_unlock(&c->lock);
                    continue;
                }
                buffered=count; buffer_index=0;
            }
            if(!pending) {
                unsigned char *data=read_buffer+buffer_index*CD_FRAMESIZE_RAW;
                for(unsigned i=0;i<CD_FRAMESIZE_RAW;i+=2) {
                    int16_t sample=(int16_t)((uint16_t)data[i]|((uint16_t)data[i+1]<<8));
                    clip_data[i/2]=sample;
                    sample=(int16_t)(sample>>2); data[i]=(unsigned char)sample; data[i+1]=(unsigned char)((uint16_t)sample>>8);
                }
                if(!audio_pipeline_process(&c->session,44100,PCM_QUARTER,c->endpoint,data,588)) {
                    cleanup(c,true); opened=false;
                    pthread_mutex_lock(&c->lock); c->failed=true; pthread_mutex_unlock(&c->lock); continue;
                }
                if(c->bt_mode) {
                    /* One CD sector is 588 frames at 44.1 kHz, exactly 640
                     * frames at 48 kHz. BlueALSA may advertise 44.1 kHz to
                     * ALSA plug but reject it when installing hw params. */
                    const int16_t *source=(const int16_t *)data;
                    for(unsigned frame=0;frame<640;++frame) {
                        unsigned position=frame*147, index=position/160;
                        unsigned fraction=position%160, next=index<587?index+1:587;
                        for(unsigned channel=0;channel<2;++channel) {
                            int32_t a=source[index*2+channel], b=source[next*2+channel];
                            bt_data[frame*2+channel]=(int16_t)((a*(int32_t)(160-fraction)+
                                b*(int32_t)fraction)/160);
                        }
                    }
                }
                pending=c->bt_mode?640:588;
            }
            unsigned char *data=read_buffer+buffer_index*CD_FRAMESIZE_RAW;
            uint32_t write_began=ticks();
            int n=c->bt_mode?bt_output_write(&c->session.output,bt_data+(640-pending)*2,pending,
                    volume,muted):pcm_writei(c->sink,data+(588-pending)*4,pending);
            uint32_t write_elapsed=ticks()-write_began;
            if(write_elapsed>25) fprintf(stderr,"CD_WRITE_SLOW sector=%u elapsed_ms=%u frames=%u rc=%d\n",
                c->sector,write_elapsed,pending,n);
            if(c->bt_mode && n<0) {
                pending=buffered=0;
                if(!audio_session_close_bt(&c->session)) {
                    cleanup(c,true); opened=false;
                    pthread_mutex_lock(&c->lock); c->failed=true; pthread_mutex_unlock(&c->lock);
                    continue;
                }
                bt_output_set_state(AUDIO_OUTPUT_BT_ERROR);
                fprintf(stderr,"CD_OUTPUT bluetooth write_failed=1 sector=%u\n",c->sector);
                sleep_ms(500); continue;
            }
            if(n<0 || (unsigned)n>pending) { cleanup(c,true); opened=false; pthread_mutex_lock(&c->lock); c->failed=true; pthread_mutex_unlock(&c->lock); continue; }
            if(n) {
                unsigned output_frames=c->bt_mode?640:588;
                unsigned start=(output_frames-pending)*588/output_frames;
                unsigned end=(output_frames-pending+(unsigned)n)*588/output_frames;
                music_clip_feed(RADIO_CD,clip_data+start*2,end-start,44100);
            }
            pending-=(unsigned)n;
            if(!pending) {
                ++c->sector; ++buffer_index; --buffered;
                pthread_mutex_lock(&c->lock);
                c->snapshot.track=s.tracks[c->cursor]; c->snapshot.duration=s.durations[c->cursor];
                c->snapshot.elapsed=(unsigned)(c->sector-c->start_lba[c->cursor])/75;
                c->snapshot.repeat=c->repeat; c->snapshot.shuffle=c->shuffle;
                if(!(c->sector%75)) ++c->snapshot.revision;
                pthread_mutex_unlock(&c->lock);
            } else sleep_ms(2);
        } else sleep_ms(20);
    }
    if(c->metadata_running) pthread_join(c->metadata_thread,NULL);
    if(opened) cleanup(c,true);
    if(c->fd>=0) close(c->fd);
    bool dvd_safe=pin(BOARD_DVD_POWER,0);
    pthread_mutex_lock(&c->lock);
    if(!dvd_safe) c->snapshot.safe=false;
    pthread_mutex_unlock(&c->lock);
    audio_pipeline_reset(&c->session);
    return NULL;
}
static bool start(void *ctx,radio_source_t source,unsigned item,uint32_t request,uint32_t now)
{
    cd_audio_t *c=ctx;
    if(source!=RADIO_CD) return c->upstream.start(c->upstream.context,source,item,request,now);
    if(c->scan && !c->scan->running && !atomic_load(&c->scan->released)) return false;
    pthread_mutex_lock(&c->lock);
    bool ok=c->running && c->snapshot.safe && !c->selected && !c->active &&
        c->snapshot.state!=CD_REARMING && c->snapshot.state!=CD_EJECTING;
    if(ok) { c->deferred=c->scan && c->scan->running;
        c->selected=true; c->active=!c->deferred; c->stopping=false; c->started=false;
        c->ended=false; c->failed=false; c->item=item; c->request=request; c->pause=false;
        c->snapshot.track=0; c->snapshot.elapsed=0; c->snapshot.duration=0;
        ++c->snapshot.revision; }
    pthread_mutex_unlock(&c->lock);
    if(ok && c->deferred) fm_scan_cancel(c->scan);
    return ok;
}
static bool stop(void *ctx,uint32_t request)
{
    cd_audio_t *c=ctx;
    pthread_mutex_lock(&c->lock);
    bool selected=c->selected;
    if(selected) { c->request=request; c->stopping=true; atomic_store(&c->cancel,true); }
    pthread_mutex_unlock(&c->lock);
    if(selected) (void)board_request(BOARD_AMP_UNMUTE,0);
    return selected?false:c->upstream.stop(c->upstream.context,request);
}
static bool poll(void *ctx,uint32_t now,audio_result_t *result)
{
    cd_audio_t *c=ctx; bool selected,stopping,releasing,started,ended,failed,safe;
    uint32_t request;
    if(c->deferred) {
        fm_scan_poll(c->scan);
        if(c->scan->running) return false;
        c->deferred=false;
        pthread_mutex_lock(&c->lock);
        if(!atomic_load(&c->scan->released)) {
            c->snapshot.safe=false; c->failed=true;
        } else if(c->selected && !c->stopping && !c->releasing) c->active=true;
        pthread_mutex_unlock(&c->lock);
    }
    pthread_mutex_lock(&c->lock);
    selected=c->selected; stopping=c->stopping; releasing=c->releasing; started=c->started;
    ended=c->ended; failed=c->failed;
    safe=c->snapshot.safe && (!c->scan || atomic_load(&c->scan->released)); request=c->request;
    if(started) c->started=false;
    if(ended) c->ended=false;
    if(failed) c->failed=false;
    if(releasing && !stopping) c->releasing=false;
    pthread_mutex_unlock(&c->lock);
    if(releasing && !stopping) { *result=(audio_result_t){request,safe?AUDIO_RELEASED:AUDIO_FAILED}; return true; }
    if(!selected && !stopping) return c->upstream.poll(c->upstream.context,now,result);
    if(stopping) return false;
    if(ended || failed || started) {
        *result=(audio_result_t){request,failed?AUDIO_FAILED:ended?AUDIO_ENDED:AUDIO_STARTED}; return true;
    }
    return false;
}
static unsigned frequency(void *ctx)
{ cd_audio_t *c=ctx; return c->upstream.fm_frequency?c->upstream.fm_frequency(c->upstream.context):0; }
audio_port_t cd_audio_port(cd_audio_t *c,audio_port_t upstream,fm_scan_t *scan)
{
    memset(c,0,sizeof(*c)); c->upstream=upstream; c->fd=-1;
    c->scan=scan;
    c->session.output.fd=-1;
    pthread_mutex_init(&c->lock,NULL); atomic_init(&c->cancel,false); atomic_init(&c->done,false);
    atomic_init(&c->volume,33); atomic_init(&c->muted,false);
    atomic_init(&c->disc_generation,0); atomic_init(&c->probe_generation,0);
    c->snapshot.state=CD_IDLE; c->snapshot.safe=true;
    if(pthread_create(&c->thread,NULL,worker,c)==0) c->running=true;
    audio_port_t port=upstream; port.context=c; port.start=start; port.stop=stop; port.poll=poll;
    port.fm_frequency=frequency; port.cd_start_timeout_ms=50000; port.cd_release_timeout_ms=12000;
    return port;
}
bool cd_audio_command(cd_audio_t *c,cd_command_t command)
{
    pthread_mutex_lock(&c->lock);
    bool ok=c->running && c->snapshot.safe &&
        (!c->command_pending || command==CD_CMD_EJECT) &&
        (command!=CD_CMD_EJECT || !c->active || c->stopping) &&
        (command!=CD_CMD_REFRESH || !c->active) &&
        c->snapshot.state!=CD_REARMING && c->snapshot.state!=CD_EJECTING;
    if(ok && command==CD_CMD_EJECT) atomic_fetch_add(&c->probe_generation,1);
    if(ok && command==CD_CMD_REFRESH) c->refresh_generation=atomic_load(&c->probe_generation);
    if(ok) { c->command=command; c->command_pending=true; }
    pthread_mutex_unlock(&c->lock); return ok;
}
cd_snapshot_t cd_audio_snapshot(cd_audio_t *c)
{ pthread_mutex_lock(&c->lock); cd_snapshot_t s=c->snapshot; pthread_mutex_unlock(&c->lock); return s; }
bool cd_audio_snapshot_try(cd_audio_t *c,cd_snapshot_t *snapshot)
{
    if(pthread_mutex_trylock(&c->lock)) return false;
    *snapshot=c->snapshot;
    pthread_mutex_unlock(&c->lock);
    return true;
}
void cd_audio_controls(cd_audio_t *c,unsigned volume,bool muted)
{ atomic_store(&c->volume,volume>100?100:volume); atomic_store(&c->muted,muted); }
bool cd_audio_close(cd_audio_t *c)
{
    if(c->running) {
        atomic_store(&c->cancel,true); atomic_store(&c->done,true);
        if(!radio_thread_reap(c->thread,5000)) {
            (void)safe_audio(); (void)pin(BOARD_DVD_POWER,0);
            fprintf(stderr,"CD_CLOSE_TIMEOUT safe_gpio_attempted=1\n");
            return false;
        }
        c->running=false;
    }
    bool safe=cd_audio_snapshot(c).safe;
    pthread_mutex_destroy(&c->lock); return safe;
}
