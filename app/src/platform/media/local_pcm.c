#define _GNU_SOURCE
#include "src/platform/media/local_pcm.h"
#include "src/services/media/music_clip.h"
#include <errno.h>
#include <fcntl.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/wait.h>
#include <unistd.h>
#include <spawn.h>
#include <sys/socket.h>
#include <time.h>
extern char **environ;
uint32_t media_ms(void) { struct timespec t; clock_gettime(CLOCK_MONOTONIC,&t); return (uint32_t)((uint64_t)t.tv_sec*1000+t.tv_nsec/1000000); }
void media_sleep(unsigned n) { struct timespec t={n/1000,(long)(n%1000)*1000000}; nanosleep(&t,NULL); }
bool media_delay(sd_audio_t *s,unsigned n) { uint32_t began=media_ms(); while(media_ms()-began<n) { if(atomic_load(&s->cancel)) return false; media_sleep(5); } return true; }
static bool pin(board_control_t p,unsigned value)
{
    if(!board_request(p,value)) return false;
    for(unsigned i=0;i<100;++i) { unsigned actual; if(board_read(p,&actual) && actual==value) return true; media_sleep(5); }
    return false;
}
static bool safe(void)
{
    bool ok=pin(BOARD_AMP_UNMUTE,0);
    if(!pin(BOARD_AMP_FAULT,1)) ok=false;
    if(!pin(BOARD_AMP_POWER,0)) ok=false;
    if(!pin(BOARD_SPEAKER_L,0)) ok=false;
    if(!pin(BOARD_SPEAKER_R,0)) ok=false;
    return ok;
}
bool media_reap(pid_t child)
{
    if(child<=0) return true;
    if(kill(child,SIGKILL)<0 && errno!=ESRCH) return false;
    uint32_t began=media_ms();
    do { int status; pid_t p=waitpid(child,&status,WNOHANG); if(p==child) return true; if(p<0 && errno!=EINTR) return false; media_sleep(5); } while(media_ms()-began<1500);
    return false;
}
bool media_decoder(int file,bool video,unsigned dvd,uint64_t offset_frames,int *pipe_fd,int *control,pid_t *child)
{
    int pipes[2]; if(pipe2(pipes,O_CLOEXEC)) return false;
    if(fcntl(pipes[0],F_SETFL,O_NONBLOCK)<0 || (video && fcntl(pipes[0],F_SETPIPE_SZ,4096)<0)) { close(pipes[0]); close(pipes[1]); return false; }
    posix_spawn_file_actions_t actions;
    if(posix_spawn_file_actions_init(&actions)) { close(pipes[0]); close(pipes[1]); return false; }
    int ipc[2]={-1,-1};
    if(video && socketpair(AF_UNIX,SOCK_STREAM|SOCK_CLOEXEC,0,ipc)) {
        posix_spawn_file_actions_destroy(&actions); close(pipes[0]); close(pipes[1]); return false;
    }
    char offset[32]; snprintf(offset,sizeof(offset),"%llu",(unsigned long long)offset_frames);
    char title[12]; snprintf(title,sizeof(title),"%u",dvd);
    char *args[]={"radio4g-ui",video?"--local-video":"--sd-decode","198",offset,video?title:NULL,NULL};
    pid_t spawned=0;
    bool ok=(!video || !posix_spawn_file_actions_adddup2(&actions,ipc[1],197)) &&
        !posix_spawn_file_actions_adddup2(&actions,file,198) &&
        !posix_spawn_file_actions_adddup2(&actions,pipes[1],1) &&
        !posix_spawn(&spawned,"/proc/self/exe",&actions,NULL,args,environ);
    posix_spawn_file_actions_destroy(&actions); close(pipes[1]);
    if(video) close(ipc[1]);
    *control=ipc[0];
    if(!ok) { close(pipes[0]); return false; }
    *child=spawned;
    *pipe_fd=pipes[0];
    return true;
}

bool local_pcm_init(local_pcm_t *pcm,unsigned capacity)
{
    *pcm=(local_pcm_t){.session=AUDIO_SESSION_INIT,.capacity=capacity,.old_volume=101,
        .endpoint=OUTPUT_INTERNAL,.buffer=calloc(capacity,4)};
    return pcm->buffer && safe();
}
bool local_pcm_reset(local_pcm_t *pcm)
{
    audio_pipeline_reset(&pcm->session);
    pcm->head=pcm->count=pcm->filtered=0;
    pcm->buffered=pcm->unmuted=false;
    return !pcm->opened || (pin(BOARD_AMP_UNMUTE,0) && web_pcm_reset());
}
bool local_pcm_close(local_pcm_t *pcm)
{
    bool ok=audio_session_close_bt(&pcm->session);
    bt_output_set_state(AUDIO_OUTPUT_NONE);
    audio_pipeline_reset(&pcm->session);
    if(!safe()) ok=false;
    if(pcm->opened && !web_pcm_close()) ok=false;
    free(pcm->buffer);
    return ok;
}
/* Callers reserve space for a full decoder packet before reading. */
void local_pcm_push(local_pcm_t *pcm,const unsigned char *data,unsigned frames)
{
    unsigned tail=(pcm->head+pcm->count)%pcm->capacity;
    unsigned first=frames<pcm->capacity-tail?frames:pcm->capacity-tail;
    memcpy(pcm->buffer+2*tail,data,first*4);
    if(first<frames) memcpy(pcm->buffer,data+first*4,(frames-first)*4);
    pcm->count+=frames;
}
bool local_pcm_step(local_pcm_t *pcm,sd_audio_t *s,unsigned generation,bool video,bool eof)
{
    if(pcm->count>=(video?1152u:48000u) || (eof && pcm->count)) pcm->buffered=true;
    char address[18];
    output_endpoint_t next=output_requested(bt_output_target(address));
    if(audio_route_changed(&pcm->session,pcm->endpoint,next,address)) {
        if(!safe() || (pcm->opened && !web_pcm_close()) ||
           !audio_session_close_bt(&pcm->session)) { return false; }
        pcm->opened=pcm->powered=pcm->unmuted=false;
        pcm->head=(pcm->head+pcm->filtered)%pcm->capacity; pcm->count-=pcm->filtered; pcm->filtered=0;
        audio_pipeline_reset(&pcm->session);
        pcm->old_volume=101; pcm->volume_retry=false;
        pcm->endpoint=next;
    }
    if(pcm->buffered && pcm->endpoint==OUTPUT_BLUETOOTH && pcm->session.output.fd<0) {
        if(!audio_session_open_bt(&pcm->session,address,48000)) { return false; }
        bt_output_set_state(AUDIO_OUTPUT_BT_ACTIVE);
    }
    if(pcm->buffered && pcm->endpoint!=OUTPUT_BLUETOOTH && !pcm->opened &&
            !audio_local_open(&pcm->opened,48000,pcm->endpoint,pin)) { return false; }
    if(pcm->buffered && !pcm->powered && pcm->endpoint!=OUTPUT_JACK && pcm->endpoint!=OUTPUT_BLUETOOTH) {
        if(!pin(BOARD_AMP_POWER,1) || !media_delay(s,2000) || !pin(BOARD_AMP_FAULT,0) || !media_delay(s,1000)) { return false; }
        pcm->powered=true; pcm->progress=media_ms();
    }
    if((pcm->opened || pcm->session.output.fd>=0) && pcm->count && pcm->buffered) {
        unsigned volume=atomic_load(&s->volume); bool muted=atomic_load(&s->muted);
        if(pcm->volume_retry || volume!=pcm->old_volume || muted!=pcm->old_mute) {
            if(pcm->opened && !web_pcm_volume(volume,muted)) {
                if(!pcm->volume_retry) { pcm->volume_retry=true; return true; }
                return false;
            }
            pcm->volume_retry=false;
            pcm->old_volume=volume; pcm->old_mute=muted;
        }
        if(!pcm->unmuted) {
            if(atomic_load(&s->cancel) || (!s->dvd && !sd_catalog_valid(s->catalog,generation)) || (pcm->powered && !pin(BOARD_AMP_UNMUTE,1))) { return false; }
            pcm->unmuted=true;
            if(pcm->opened) bt_output_set_state(output_state_for(pcm->endpoint));
        }
        unsigned frames=pcm->count<1024?pcm->count:1024; if(frames>pcm->capacity-pcm->head) frames=pcm->capacity-pcm->head;
        if(!pcm->filtered) {
            if(!audio_pipeline_process(&pcm->session,48000,video?PCM_UNSCALED:PCM_QUARTER,pcm->endpoint,
                                      pcm->buffer+pcm->head*2,frames)) { return false; }
            pcm->filtered=frames;
        }
        frames=pcm->filtered;
        int n=audio_output_write(&pcm->session,pcm->session.output.fd>=0,pcm->buffer+pcm->head*2,frames,volume,muted);
        if(n<0 || (unsigned)n>frames) {
            fprintf(stderr,"SD_OUTPUT_FAIL rc=%d frames=%u endpoint=%u buffered=%u count=%u\n",
                    n,frames,pcm->endpoint,pcm->buffered,pcm->count);
            return false;
        }
        if(n) {
            music_clip_feed(s->dvd?RADIO_CD:RADIO_SD,pcm->buffer+pcm->head*2,(unsigned)n,48000);
            pcm->filtered-=(unsigned)n;
            pcm->head=(pcm->head+(unsigned)n)%pcm->capacity; pcm->count-=(unsigned)n; pcm->played+=(unsigned)n;
        }
    }
    return true;
}
