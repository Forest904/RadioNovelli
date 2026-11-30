#define _GNU_SOURCE
#include "services/pcm_equalizer.h"
#include "platform/eq_settings.h"
#include "platform/local_output.h"
#include "platform/bt_output.h"
#include "platform/sd_audio.h"
#include "platform/thread_reap.h"
#include "platform/web_pcm.h"
#include "services/music_clip.h"
#include "platform/board_port.h"
#include "services/sd_decode.h"
#include <errno.h>
#include <fcntl.h>
#include <signal.h>
#include <spawn.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/wait.h>
#include <time.h>
#include <unistd.h>
extern char **environ;
static uint32_t ms(void) { struct timespec t; clock_gettime(CLOCK_MONOTONIC,&t); return (uint32_t)((uint64_t)t.tv_sec*1000+t.tv_nsec/1000000); }
static void sleep_ms(unsigned n) { struct timespec t={n/1000,(long)(n%1000)*1000000}; nanosleep(&t,NULL); }
static bool delay(sd_audio_t *s,unsigned n) { uint32_t began=ms(); while(ms()-began<n) { if(atomic_load(&s->cancel)) return false; sleep_ms(5); } return true; }
static bool pin(board_control_t p,unsigned value)
{
    if(!board_request(p,value)) return false;
    for(unsigned i=0;i<100;++i) { unsigned actual; if(board_read(p,&actual) && actual==value) return true; sleep_ms(5); }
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
static bool reap(pid_t child)
{
    if(child<=0) return true;
    if(kill(child,SIGKILL)<0 && errno!=ESRCH) return false;
    uint32_t began=ms();
    do { int status; pid_t p=waitpid(child,&status,WNOHANG); if(p==child) return true; if(p<0 && errno!=EINTR) return false; sleep_ms(5); } while(ms()-began<1500);
    return false;
}
static bool decoder(int file,uint64_t offset_frames,int *pipe_fd,pid_t *child)
{
    int pipes[2]; if(pipe2(pipes,O_CLOEXEC)) return false;
    posix_spawn_file_actions_t actions;
    if(posix_spawn_file_actions_init(&actions)) { close(pipes[0]); close(pipes[1]); return false; }
    char offset[32]; snprintf(offset,sizeof(offset),"%llu",(unsigned long long)offset_frames);
    char *args[]={"radio4g-ui","--sd-decode","198",offset,NULL};
    bool ok=!posix_spawn_file_actions_adddup2(&actions,file,198) &&
        !posix_spawn_file_actions_adddup2(&actions,pipes[1],1) &&
        !posix_spawn(child,"/proc/self/exe",&actions,NULL,args,environ);
    posix_spawn_file_actions_destroy(&actions); close(pipes[1]);
    if(!ok) { close(pipes[0]); return false; }
    *pipe_fd=pipes[0];
    if(fcntl(*pipe_fd,F_SETFL,O_NONBLOCK)) { close(*pipe_fd); (void)reap(*child); *child=0; return false; }
    return true;
}
static void order(unsigned *list,unsigned count,unsigned first,bool shuffle)
{
    for(unsigned i=0;i<count;++i) list[i]=i;
    if(!shuffle) return;
    list[first]=0; list[0]=first;
    uint32_t seed=ms()|1;
    for(unsigned i=count;i>2;--i) { seed^=seed<<13; seed^=seed>>17; seed^=seed<<5; unsigned j=1+seed%(i-1),tmp=list[i-1]; list[i-1]=list[j]; list[j]=tmp; }
}
static void *worker(void *context)
{
    pcm_equalizer_t *eq=NULL;
    sd_audio_t *s=context; unsigned playlist[SD_MAX_FILES];
    sd_snapshot_t index=sd_catalog_snapshot(s->catalog); sd_play_snapshot_t status=sd_audio_snapshot(s);
    unsigned pos=status.shuffle?0:status.item,generation=0;
    uint64_t seek=0;
    order(playlist,index.count,status.item,status.shuffle);
    bool failed=false,cleanup_ok=true,opened=false,powered=false,paused=false,finished=false,unmuted=false;
    int file=-1,pipe_fd=-1; pid_t child=0;
    uint64_t played=0; uint32_t progress=ms();
    enum { CAPACITY=48000 };
    int16_t *buffer=calloc(CAPACITY,4); unsigned head=0,count=0,filtered=0;
    unsigned char wire[sizeof(web_packet_t)+1152*4]; size_t used=0;
    output_endpoint_t endpoint=OUTPUT_INTERNAL;
    bt_output_t bt={.fd=-1};
    bool eof=false,buffered=false; unsigned old_volume=101; bool old_mute=false,volume_retry=false;
    if(!buffer || !index.count || status.item>=index.count || !safe()) { failed=true; goto done; }
restart:
    pcm_equalizer_close(&eq);
    if(opened && (!pin(BOARD_AMP_UNMUTE,0) || !web_pcm_reset())) { failed=true; goto done; }
    unmuted=false;
    if(child && !reap(child)) { cleanup_ok=false; failed=true; goto done; } child=0;
    if(pipe_fd>=0) close(pipe_fd);
    pipe_fd=-1;
    if(file>=0) { close(file); sd_catalog_release(s->catalog); file=-1; }
    head=count=filtered=0; used=0; eof=false; buffered=false; played=seek;
    file=sd_catalog_open(s->catalog,playlist[pos],&generation);
    if(file<0 || generation!=index.generation || !decoder(file,seek,&pipe_fd,&child)) { failed=true; goto done; }
    pthread_mutex_lock(&s->lock);
    s->snapshot.item=playlist[pos]; s->snapshot.elapsed=(unsigned)(seek/48000); s->snapshot.duration=0; ++s->snapshot.revision;
    pthread_mutex_unlock(&s->lock);
    progress=ms(); fprintf(stderr,"SD_PLAY item=%u seek_frames=%llu\n",playlist[pos],(unsigned long long)seek);
    while(!atomic_load(&s->cancel)) {
        if(!sd_catalog_valid(s->catalog,generation)) { failed=true; break; }
        pthread_mutex_lock(&s->lock);
        bool has=s->command_pending; cd_command_t command=s->command; s->command_pending=false;
        pthread_mutex_unlock(&s->lock);
        if(has) {
            fprintf(stderr,"SD_ACTION command=%u\n",command);
            if(command==CD_CMD_PAUSE || command==CD_CMD_RESUME) {
                paused=command==CD_CMD_PAUSE;
                if(opened && (!pin(BOARD_AMP_UNMUTE,0) || !web_pcm_reset())) { failed=true; break; }
                unmuted=false;
                pthread_mutex_lock(&s->lock); s->snapshot.paused=paused; ++s->snapshot.revision; pthread_mutex_unlock(&s->lock);
                if(!paused) { seek=played; goto restart; }
            } else if(command==CD_CMD_REPEAT || command==CD_CMD_SHUFFLE) {
                pthread_mutex_lock(&s->lock);
                if(command==CD_CMD_REPEAT) s->snapshot.repeat=!s->snapshot.repeat;
                else { s->snapshot.shuffle=!s->snapshot.shuffle; order(playlist,index.count,playlist[pos],s->snapshot.shuffle); pos=s->snapshot.shuffle?0:s->snapshot.item; }
                ++s->snapshot.revision; pthread_mutex_unlock(&s->lock);
            } else if(command==CD_CMD_PREVIOUS || command==CD_CMD_NEXT || command==CD_CMD_SEEK_BACK || command==CD_CMD_SEEK_FORWARD) {
                seek=0;
                if(command==CD_CMD_PREVIOUS && pos) --pos;
                if(command==CD_CMD_NEXT && pos+1<index.count) ++pos;
                if(command==CD_CMD_SEEK_BACK) seek=played>480000?played-480000:0;
                if(command==CD_CMD_SEEK_FORWARD) { status=sd_audio_snapshot(s); seek=played+480000; if(status.duration && seek>=(uint64_t)status.duration*48000) seek=(uint64_t)status.duration*48000; }
                goto restart;
            }
        }
        if(paused) { progress=ms(); sleep_ms(10); continue; }
        if(!eof && count<=CAPACITY-1152) {
            size_t target=sizeof(web_packet_t); web_packet_t p;
            if(used>=sizeof(p)) { memcpy(&p,wire,sizeof(p)); if(p.magic!=WEB_PACKET_MAGIC || p.frames>1152) { failed=true; break; } target+=p.frames*4; }
            ssize_t n=read(pipe_fd,wire+used,target-used);
            if(n>0) used+=(size_t)n;
            else if(!n || (errno!=EAGAIN && errno!=EINTR)) { failed=true; break; }
            if(used>=sizeof(p)) {
                memcpy(&p,wire,sizeof(p));
                if(p.magic!=WEB_PACKET_MAGIC || p.frames>1152) { failed=true; break; }
                if(p.kind==SD_PACKET_INFO && !p.frames) {
                    pthread_mutex_lock(&s->lock); s->snapshot.duration=p.rate; ++s->snapshot.revision; pthread_mutex_unlock(&s->lock); used=0;
                } else if(p.kind==SD_PACKET_END && !p.frames) { eof=true; used=0; }
                else if(p.kind==WEB_PACKET_PCM && p.rate==48000 && p.frames && used==sizeof(p)+p.frames*4) {
                    for(unsigned i=0;i<p.frames;++i) memcpy(buffer+2*((head+count+i)%CAPACITY),wire+sizeof(p)+i*4,4);
                    count+=p.frames; used=0; progress=ms();
                } else if(p.kind!=WEB_PACKET_PCM) { failed=true; break; }
            }
        }
        if(count>=12000 || (eof && count)) buffered=true;
        char address[18];
        output_endpoint_t next=output_requested(bt_output_target(address));
        if(next!=endpoint || (bt.fd>=0 && strcmp(bt.address,address))) {
            if(!safe() || (opened && !web_pcm_close()) ||
               (bt.fd>=0 && !bt_output_close(&bt))) { failed=true; break; }
            opened=powered=unmuted=false;
            head=(head+filtered)%CAPACITY; count-=filtered; filtered=0;
            pcm_equalizer_close(&eq);
            old_volume=101; volume_retry=false;
            endpoint=next;
        }
        if(buffered && endpoint==OUTPUT_BLUETOOTH && bt.fd<0) {
            if(!bt_output_open(&bt,address,48000)) { failed=true; break; }
            bt_output_set_state(AUDIO_OUTPUT_BT_ACTIVE);
        }
        if(buffered && endpoint!=OUTPUT_BLUETOOTH && !opened) { opened=true; if(!web_pcm_open(48000) || !output_relays(endpoint,pin) || !web_pcm_route(endpoint)) { failed=true; break; } }
        if(buffered && !powered && endpoint!=OUTPUT_JACK && endpoint!=OUTPUT_BLUETOOTH) {
            if(!pin(BOARD_AMP_POWER,1) || !delay(s,2000) || !pin(BOARD_AMP_FAULT,0) || !delay(s,1000)) { failed=true; break; }
            powered=true; progress=ms();
        }
        if((opened || bt.fd>=0) && count && buffered) {
            unsigned volume=atomic_load(&s->volume); bool muted=atomic_load(&s->muted);
            if(volume_retry || volume!=old_volume || muted!=old_mute) {
                if(opened && !web_pcm_volume(volume,muted)) {
                    if(!volume_retry) { volume_retry=true; continue; }
                    failed=true; break;
                }
                volume_retry=false;
                old_volume=volume; old_mute=muted;
            }
            if(!unmuted) {
                if(atomic_load(&s->cancel) || !sd_catalog_valid(s->catalog,generation) || (powered && !pin(BOARD_AMP_UNMUTE,1))) { failed=true; break; }
                unmuted=true;
                if(opened) bt_output_set_state(output_state_for(endpoint));
            }
            unsigned frames=count<1024?count:1024; if(frames>CAPACITY-head) frames=CAPACITY-head;
            if(!filtered) {
                if(!pcm_equalizer_process(&eq,48000,eq_settings_snapshot().curve[output_curve(endpoint)],
                                          buffer+head*2,frames)) { failed=true; break; }
                filtered=frames;
            }
            frames=filtered;
            int n=bt.fd>=0?bt_output_write(&bt,buffer+head*2,frames,volume,muted):web_pcm_write(buffer+head*2,frames);
            if(n<0 || (unsigned)n>frames) { failed=true; break; }
            if(n) {
                music_clip_feed(RADIO_SD,buffer+head*2,(unsigned)n,48000);
                filtered-=(unsigned)n;
                head=(head+(unsigned)n)%CAPACITY; count-=(unsigned)n; played+=(unsigned)n;
                pthread_mutex_lock(&s->lock);
                if(!s->snapshot.playing) { s->snapshot.playing=true; s->started=true; ++s->snapshot.revision; }
                if(s->snapshot.elapsed!=played/48000) { s->snapshot.elapsed=(unsigned)(played/48000); ++s->snapshot.revision; }
                pthread_mutex_unlock(&s->lock);
            }
        }
        if(eof && !count) {
            if(!delay(s,100)) break; /* drain <=4096 frames */
            status=sd_audio_snapshot(s); seek=0;
            if(status.repeat) { fprintf(stderr,"SD_REPEAT item=%u\n",playlist[pos]); goto restart; }
            if(pos+1<index.count) { ++pos; goto restart; }
            finished=true; break;
        }
        if(ms()-progress>15000) { failed=true; break; }
        sleep_ms(2);
    }
done:
    if(bt.fd>=0 && !bt_output_close(&bt)) cleanup_ok=false;
    bt_output_set_state(AUDIO_OUTPUT_NONE);
    pcm_equalizer_close(&eq);
    if(!safe()) cleanup_ok=false;
    if(opened && !web_pcm_close()) cleanup_ok=false;
    if(child && !reap(child)) cleanup_ok=false;
    if(pipe_fd>=0) close(pipe_fd);
    if(file>=0) { close(file); sd_catalog_release(s->catalog); }
    free(buffer);
    pthread_mutex_lock(&s->lock); s->snapshot.safe=cleanup_ok;
    s->snapshot.failed=failed && !atomic_load(&s->cancel); s->snapshot.playing=false; s->snapshot.paused=false; ++s->snapshot.revision;
    pthread_mutex_unlock(&s->lock);
    fprintf(stderr,"SD_AUDIO_CLEANUP safe=%u failed=%u end=%u\n",cleanup_ok,failed,finished);
    atomic_store(&s->done,true); return NULL;
}
static bool launch(sd_audio_t *s)
{
    atomic_store(&s->done,false); atomic_store(&s->cancel,false);
    s->running=pthread_create(&s->thread,NULL,worker,s)==0; return s->running;
}
static bool start(void *ctx,radio_source_t source,unsigned item,uint32_t request,uint32_t now)
{
    sd_audio_t *s=ctx;
    if(source!=RADIO_SD) return s->upstream.start(s->upstream.context,source,item,request,now);
    sd_snapshot_t index=sd_catalog_snapshot(s->catalog);
    if((item>>11)!=(index.generation&0x1fffffu)) return false;
    item&=SD_MAX_FILES-1;
    if(s->selected || !s->snapshot.safe || item>=index.count || (index.state!=SD_READY && index.state!=SD_CANCELLED)) return false;
    s->selected=true; s->stopping=s->reported=false; s->request=request;
    pthread_mutex_lock(&s->lock); s->started=false; s->command_pending=false;
    s->snapshot.item=item; s->snapshot.elapsed=s->snapshot.duration=0; s->snapshot.failed=false; ++s->snapshot.revision; pthread_mutex_unlock(&s->lock);
    if(s->scan && s->scan->running) { fm_scan_cancel(s->scan); s->deferred=true; return true; }
    if(s->scan && !atomic_load(&s->scan->released) && s->scan->failed) { s->selected=false; return false; }
    return launch(s);
}
static bool stop(void *ctx,uint32_t request)
{
    sd_audio_t *s=ctx;
    if(!s->selected) return s->upstream.stop(s->upstream.context,request);
    s->request=request; s->stopping=true; atomic_store(&s->cancel,true); return false;
}
static bool poll(void *ctx,uint32_t now,audio_result_t *result)
{
    sd_audio_t *s=ctx;
    if(!s->selected) return s->upstream.poll(s->upstream.context,now,result);
    *result=(audio_result_t){s->request,AUDIO_FAILED};
    if(s->deferred) {
        fm_scan_poll(s->scan); if(s->scan->running) return false;
        s->deferred=false;
        if(!atomic_load(&s->scan->released)) { s->snapshot.safe=false; s->reported=true; return true; }
        if(!s->stopping && !launch(s)) { s->reported=true; return true; }
    }
    if(s->running && atomic_load(&s->done) && !pthread_tryjoin_np(s->thread,NULL))
        s->running=false;
    sd_play_snapshot_t snap=sd_audio_snapshot(s);
    if(!s->running) {
        if(s->stopping) { s->selected=false; result->event=snap.safe?AUDIO_RELEASED:AUDIO_FAILED; return true; }
        if(!s->reported) { s->reported=true; result->event=snap.failed || !snap.safe?AUDIO_FAILED:AUDIO_ENDED; return true; }
        return false;
    }
    pthread_mutex_lock(&s->lock); bool started=s->started; s->started=false; pthread_mutex_unlock(&s->lock);
    if(started && !s->stopping) { result->event=AUDIO_STARTED; return true; }
    return false;
}
static unsigned frequency(void *ctx) { sd_audio_t *s=ctx; return s->upstream.fm_frequency?s->upstream.fm_frequency(s->upstream.context):0; }
audio_port_t sd_audio_port(sd_audio_t *s,audio_port_t upstream,sd_catalog_t *catalog,fm_scan_t *scan)
{
    memset(s,0,sizeof(*s)); s->upstream=upstream; s->catalog=catalog; s->scan=scan; s->snapshot.safe=true;
    pthread_mutex_init(&s->lock,NULL); atomic_init(&s->cancel,false); atomic_init(&s->done,false); atomic_init(&s->volume,33); atomic_init(&s->muted,false);
    audio_port_t port=upstream; port.context=s; port.start=start; port.stop=stop; port.poll=poll; port.fm_frequency=frequency; return port;
}
bool sd_audio_command(sd_audio_t *s,cd_command_t command)
{
    pthread_mutex_lock(&s->lock);
    bool ok=!s->command_pending && command>=CD_CMD_PAUSE && command<=CD_CMD_SHUFFLE && s->selected && !s->stopping;
    if(ok) { s->command=command; s->command_pending=true; }
    pthread_mutex_unlock(&s->lock); return ok;
}
sd_play_snapshot_t sd_audio_snapshot(sd_audio_t *s) { pthread_mutex_lock(&s->lock); sd_play_snapshot_t snap=s->snapshot; pthread_mutex_unlock(&s->lock); return snap; }
bool sd_audio_snapshot_try(sd_audio_t *s,sd_play_snapshot_t *snapshot)
{
    if(pthread_mutex_trylock(&s->lock)) return false;
    *snapshot=s->snapshot;
    pthread_mutex_unlock(&s->lock);
    return true;
}
void sd_audio_controls(sd_audio_t *s,unsigned volume,bool muted) { atomic_store(&s->volume,volume>100?100:volume); atomic_store(&s->muted,muted); }
bool sd_audio_close(sd_audio_t *s)
{
    atomic_store(&s->cancel,true);
    if(s->running) { if(!radio_thread_reap(s->thread,5000)) return false; s->running=false; }
    return sd_audio_snapshot(s).safe;
}
