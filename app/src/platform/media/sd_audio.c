#define _GNU_SOURCE
#include "src/services/media/pcm_equalizer.h"
#include "src/platform/audio/eq_settings.h"
#include "src/platform/audio/local_output.h"
#include "src/platform/audio/output.h"
#include "src/platform/media/sd_audio.h"
#include "src/platform/media/local_video.h"
#include "src/platform/workers/thread_reap.h"
#include "src/services/media/music_clip.h"
#include "src/platform/linux/board_port.h"
#include "src/services/media/sd_decode.h"
#include <errno.h>
#include <fcntl.h>
#include <signal.h>
#include <spawn.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/wait.h>
#include <sys/socket.h>
#include <limits.h>
#include <linux/cdrom.h>
#include <sys/ioctl.h>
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
static bool decoder(int file,bool video,unsigned dvd,uint64_t offset_frames,int *pipe_fd,int *control,pid_t *child)
{
    int pipes[2]; if(pipe2(pipes,O_CLOEXEC)) return false;
    if(video && fcntl(pipes[0],F_SETPIPE_SZ,4096)<0) { close(pipes[0]); close(pipes[1]); return false; }
    posix_spawn_file_actions_t actions;
    if(posix_spawn_file_actions_init(&actions)) { close(pipes[0]); close(pipes[1]); return false; }
    int ipc[2]={-1,-1};
    if(video && socketpair(AF_UNIX,SOCK_STREAM|SOCK_CLOEXEC,0,ipc)) {
        posix_spawn_file_actions_destroy(&actions); close(pipes[0]); close(pipes[1]); return false;
    }
    char offset[32]; snprintf(offset,sizeof(offset),"%llu",(unsigned long long)offset_frames);
    char title[12]; snprintf(title,sizeof(title),"%u",dvd);
    char *args[]={"radio4g-ui",video?"--local-video":"--sd-decode","198",offset,video?title:NULL,NULL};
    bool ok=(!video || !posix_spawn_file_actions_adddup2(&actions,ipc[1],197)) &&
        !posix_spawn_file_actions_adddup2(&actions,file,198) &&
        !posix_spawn_file_actions_adddup2(&actions,pipes[1],1) &&
        !posix_spawn(child,"/proc/self/exe",&actions,NULL,args,environ);
    posix_spawn_file_actions_destroy(&actions); close(pipes[1]);
    if(video) close(ipc[1]);
    *control=ipc[0];
    if(!ok) { close(pipes[0]); return false; }
    *pipe_fd=pipes[0];
    if(fcntl(*pipe_fd,F_SETFL,O_NONBLOCK)) {
        close(*pipe_fd);
        *pipe_fd=-1;
        (void)reap(*child);
        *child=0;
        return false;
    }
    return true;
}
static bool close_video(pid_t child,int control,int pcm)
{
    static const char quit[]="{\"command\":[\"quit\"]}\n";
    (void)send(control,quit,sizeof(quit)-1,MSG_NOSIGNAL|MSG_DONTWAIT);
    uint32_t began=ms();
    while(ms()-began<750) {
        int status;
        pid_t result=waitpid(child,&status,WNOHANG);
        if(result==child) return true;
        if(result<0 && errno!=EINTR) return false;
        /* Unblock a pending audio write while mpv restores the display. */
        char discard[4096];
        ssize_t discarded=read(pcm,discard,sizeof(discard));
        if(discarded<0 && errno!=EAGAIN && errno!=EINTR) break;
        sleep_ms(5);
    }
    if(kill(child,SIGKILL)<0 && errno!=ESRCH) return false;
    pid_t result;
    do { result=waitpid(child,NULL,0); } while(result<0 && errno==EINTR);
    return result==child;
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
    audio_session_t session=AUDIO_SESSION_INIT;
    sd_audio_t *s=context; unsigned playlist[SD_MAX_FILES];
    sd_snapshot_t index=sd_catalog_snapshot(s->catalog); sd_play_snapshot_t status=sd_audio_snapshot(s);
    unsigned pos=0,generation=0,track_count=0,sequence[SD_MAX_FILES];
    unsigned dvd=s->dvd; bool video=dvd!=0;
    if(dvd) { sequence[0]=0; track_count=1; }
    else {
        pthread_mutex_lock(&s->catalog->lock);
        if(s->catalog->snapshot.generation==s->generation && status.item<index.count) {
            video=s->catalog->items[status.item].kind==SD_VIDEO_FILE;
            for(unsigned i=0;i<index.count;++i) {
                if(video?i!=status.item:s->catalog->items[i].kind!=SD_AUDIO_FILE) continue;
                if(i==status.item) pos=track_count;
                sequence[track_count++]=i;
            }
        }
        pthread_mutex_unlock(&s->catalog->lock);
    }
    bool video_ready=false, video_loaded=false, video_configured=false, runtime_missing=false;
    char event_line[1024]; size_t event_length=0;
    uint64_t seek=0;
    if(track_count) order(playlist,track_count,pos,status.shuffle);
    if(status.shuffle) pos=0;
    bool failed=false,cleanup_ok=true,opened=false,powered=false,paused=false,finished=false,unmuted=false;
    int file=-1,pipe_fd=-1,control=-1; pid_t child=0;
    uint64_t played=0; uint32_t progress=ms(),video_began=0,last_disc_check=ms();
    const uint32_t idle_limit=dvd?45000u:15000u;
    const uint32_t video_start_limit=dvd?45000u:30000u;
    /* Limit queued video audio to 48 ms before the hardware PCM FIFO. */
    /* Audio from removable media can pause briefly while the filesystem reads.
     * Keep a second of decoded PCM ahead of the sink. Video stays low latency. */
    const unsigned capacity=video?2304:96000;
    int16_t *buffer=calloc(capacity,4); unsigned head=0,count=0,filtered=0;
    unsigned char wire[sizeof(web_packet_t)+1152*4]; size_t used=0;
    output_endpoint_t endpoint=OUTPUT_INTERNAL;
    bool eof=false,buffered=false; unsigned old_volume=101; bool old_mute=false,volume_retry=false;
    if(!buffer || !track_count || !safe()) { failed=true; goto done; }
restart:
    audio_pipeline_reset(&session);
    if(opened && (!pin(BOARD_AMP_UNMUTE,0) || !web_pcm_reset())) { failed=true; goto done; }
    unmuted=false;
    if(child && !reap(child)) { cleanup_ok=false; failed=true; goto done; } child=0;
    if(control>=0) { close(control); control=-1; }
    if(pipe_fd>=0) close(pipe_fd);
    pipe_fd=-1;
    if(file>=0) { close(file); if(!dvd) sd_catalog_release(s->catalog); file=-1; }
    video_ready=video_loaded=video_configured=false;
    event_length=0;
    head=count=filtered=0; used=0; eof=false; buffered=false; played=seek;
    if(dvd && (atomic_load(s->disc_generation)&0xffffffu)!=s->generation) { failed=true; goto done; }
    file=dvd?open("/dev/sr0",O_RDONLY|O_CLOEXEC|O_NONBLOCK):sd_catalog_open(s->catalog,sequence[playlist[pos]],&generation);
    if(file<0 || (!dvd && generation!=s->generation)) {
        if(video) fprintf(stderr,"LOCAL_VIDEO_FAIL phase=media_open dvd=%u errno=%d\n",
                          dvd,file<0?errno:ESTALE);
        failed=true;
        goto done;
    }
    if(!decoder(file,video,dvd,seek,&pipe_fd,&control,&child)) {
        if(video) fprintf(stderr,"LOCAL_VIDEO_FAIL phase=spawn dvd=%u\n",dvd);
        failed=true;
        goto done;
    }
    pthread_mutex_lock(&s->lock);
    s->snapshot.item=sequence[playlist[pos]]; s->snapshot.video=video; s->snapshot.elapsed=(unsigned)(seek/48000); s->snapshot.duration=0; ++s->snapshot.revision;
    pthread_mutex_unlock(&s->lock);
    progress=video_began=ms();
    fprintf(stderr,"SD_PLAY item=%u video=%u dvd=%u seek_frames=%llu ms=%u\n",
            sequence[playlist[pos]],video,dvd,(unsigned long long)seek,progress);
    while(!atomic_load(&s->cancel)) {
        if(dvd && ms()-last_disc_check>=1000) {
            last_disc_check=ms();
            if((atomic_load(s->disc_generation)&0xffffffu)!=s->generation || ioctl(file,CDROM_DRIVE_STATUS,CDSL_CURRENT)!=CDS_DISC_OK) { failed=true; break; }
        }
        if(!dvd && !sd_catalog_valid(s->catalog,generation)) { failed=true; break; }
        pthread_mutex_lock(&s->lock);
        bool has=s->command_pending; cd_command_t command=s->command; s->command_pending=false;
        pthread_mutex_unlock(&s->lock);
        if(video) {
            char events[4096];
            ssize_t bytes=recv(control,events,sizeof(events)-1,MSG_DONTWAIT);
            for(ssize_t i=0;i<bytes;++i) {
                if(events[i]!='\n') {
                    if(event_length<sizeof(event_line)-1) event_line[event_length++]=events[i];
                    continue;
                }
                event_line[event_length]=0; event_length=0;
                if(!video_configured && strstr(event_line,"\"video-reconfig\"")) {
                    video_configured=true;
                    progress=ms();
                    fprintf(stderr,"LOCAL_VIDEO_START phase=configured elapsed_ms=%u\n",progress-video_began);
                } else if(!video_loaded && strstr(event_line,"\"file-loaded\"")) {
                    video_loaded=true;
                    progress=ms();
                    fprintf(stderr,"LOCAL_VIDEO_START phase=loaded elapsed_ms=%u\n",progress-video_began);
                } else if(video_loaded && !video_ready && strstr(event_line,"\"playback-restart\"")) {
                    video_ready=true;
                    fprintf(stderr,"LOCAL_VIDEO_START phase=playing elapsed_ms=%u\n",ms()-video_began);
                    pthread_mutex_lock(&s->lock);
                    s->snapshot.playing=true; s->started=true; ++s->snapshot.revision;
                    pthread_mutex_unlock(&s->lock);
                }
            }
            if(has) {
                char position[80];
                bool absolute=command>=CD_CMD_VIDEO_PERCENT_FIRST && command<=CD_CMD_VIDEO_PERCENT_LAST;
                const char *cmd=NULL;
                switch(command) {
                case CD_CMD_VIDEO_SHOW: cmd="[\"script-message\",\"controls\",\"on\"]"; break;
                case CD_CMD_VIDEO_HIDE: cmd="[\"script-message\",\"controls\",\"off\"]"; break;
                case CD_CMD_PAUSE: cmd="[\"set_property\",\"pause\",true]"; break;
                case CD_CMD_RESUME: cmd="[\"set_property\",\"pause\",false]"; break;
                case CD_CMD_SEEK_FORWARD: cmd="[\"seek\",10]"; break;
                case CD_CMD_SEEK_BACK: cmd="[\"seek\",-10]"; break;
                default:
                    if(absolute) {
                        snprintf(position,sizeof(position),"[\"script-message\",\"seek-percent\",\"%u\"]",
                                 (unsigned)(command-CD_CMD_VIDEO_PERCENT_FIRST));
                        cmd=position;
                    }
                    break;
                }
                if(cmd) {
                    char line[128]; int len=snprintf(line,sizeof(line),"{\"command\":%s}\n",cmd);
                    if(send(control,line,(size_t)len,MSG_NOSIGNAL|MSG_DONTWAIT)!=len) { failed=true; break; }
                    if(absolute || command==CD_CMD_PAUSE || command==CD_CMD_SEEK_BACK || command==CD_CMD_SEEK_FORWARD) {
                        head=count=filtered=0; buffered=false;
                        if(opened && (!pin(BOARD_AMP_UNMUTE,0) || !web_pcm_reset())) { failed=true; break; }
                        unmuted=false;
                    }
                    if(command==CD_CMD_PAUSE || command==CD_CMD_RESUME) {
                        paused=command==CD_CMD_PAUSE;
                        pthread_mutex_lock(&s->lock); s->snapshot.paused=command==CD_CMD_PAUSE;
                        ++s->snapshot.revision; pthread_mutex_unlock(&s->lock);
                    }
                }
                has=false;
            }
        }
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
                else { s->snapshot.shuffle=!s->snapshot.shuffle; unsigned selected_pos=playlist[pos]; order(playlist,track_count,selected_pos,s->snapshot.shuffle); pos=s->snapshot.shuffle?0:selected_pos; }
                ++s->snapshot.revision; pthread_mutex_unlock(&s->lock);
            } else if(command==CD_CMD_PREVIOUS || command==CD_CMD_NEXT || command==CD_CMD_SEEK_BACK || command==CD_CMD_SEEK_FORWARD) {
                seek=0;
                if(command==CD_CMD_PREVIOUS && pos) --pos;
                if(command==CD_CMD_NEXT && pos+1<track_count) ++pos;
                if(command==CD_CMD_SEEK_BACK) seek=played>480000?played-480000:0;
                if(command==CD_CMD_SEEK_FORWARD) { status=sd_audio_snapshot(s); seek=played+480000; if(status.duration && seek>=(uint64_t)status.duration*48000) seek=(uint64_t)status.duration*48000; }
                goto restart;
            }
        }
        if(paused && !video) { progress=ms(); sleep_ms(10); continue; }
        if(video && !eof && count<=capacity-1152) {
            ssize_t n=read(pipe_fd,wire+used,1152*4-used);
            if(n>0) {
                used+=(size_t)n;
                unsigned frames=(unsigned)(used/4);
                /* Keep draining the pipe during pause so mpv can finish a pending
                 * write, process IPC, and report an exit without waiting for Resume. */
                if(!paused) {
                    for(unsigned i=0;i<frames;++i) memcpy(buffer+2*((head+count+i)%capacity),wire+i*4,4);
                    count+=frames;
                }
                used%=4; memmove(wire,wire+frames*4,used); progress=ms();
            } else if(n==0) {
                int code=0;
                pid_t ended=waitpid(child,&code,WNOHANG);
                if(ended==child) {
                    child=0;
                    if(used || !video_ready || !WIFEXITED(code) || WEXITSTATUS(code)!=0) {
                        runtime_missing=!video_ready && WIFEXITED(code) &&
                            WEXITSTATUS(code)==LOCAL_VIDEO_RUNTIME_MISSING;
                        fprintf(stderr,"LOCAL_VIDEO_FAIL phase=player_exit dvd=%u ready=%u wait_status=%d\n",
                                dvd,video_ready,code);
                        failed=true;
                        break;
                    }
                    eof=true;
                } else if(ended<0 && errno!=EINTR) { failed=true; break; }
            } else if(errno!=EAGAIN && errno!=EINTR) { failed=true; break; }
        } else if(!video && !eof && count<=capacity-1152) {
            size_t target=sizeof(web_packet_t); web_packet_t p;
            if(used>=sizeof(p)) { memcpy(&p,wire,sizeof(p)); if(p.magic!=WEB_PACKET_MAGIC || p.frames>1152) { failed=true; break; } target+=p.frames*4; }
            ssize_t n=read(pipe_fd,wire+used,target-used);
            if(n>0) used+=(size_t)n;
            else if(!n || (errno!=EAGAIN && errno!=EINTR)) {
                fprintf(stderr,"SD_PIPE_FAIL bytes=%zd errno=%d used=%zu eof=%u\n",n,errno,used,eof);
                failed=true; break;
            }
            if(used>=sizeof(p)) {
                memcpy(&p,wire,sizeof(p));
                if(p.magic!=WEB_PACKET_MAGIC || p.frames>1152) { failed=true; break; }
                if(p.kind==SD_PACKET_INFO && !p.frames) {
                    pthread_mutex_lock(&s->lock); s->snapshot.duration=p.rate; ++s->snapshot.revision; pthread_mutex_unlock(&s->lock); used=0;
                } else if(p.kind==SD_PACKET_END && !p.frames) { eof=true; used=0; }
                else if(p.kind==WEB_PACKET_PCM && p.rate==48000 && p.frames && used==sizeof(p)+p.frames*4) {
                    for(unsigned i=0;i<p.frames;++i) memcpy(buffer+2*((head+count+i)%capacity),wire+sizeof(p)+i*4,4);
                    count+=p.frames; used=0; progress=ms();
                } else if(p.kind!=WEB_PACKET_PCM) {
                    fprintf(stderr,"SD_PACKET_FAIL kind=%u rate=%u frames=%u used=%zu\n",p.kind,p.rate,p.frames,used);
                    failed=true; break;
                }
            }
        }
        if(count>=(video?1152u:48000u) || (eof && count)) buffered=true;
        char address[18];
        output_endpoint_t next=output_requested(bt_output_target(address));
        if(audio_route_changed(&session,endpoint,next,address)) {
            if(!safe() || (opened && !web_pcm_close()) ||
               !audio_session_close_bt(&session)) { failed=true; break; }
            opened=powered=unmuted=false;
            head=(head+filtered)%capacity; count-=filtered; filtered=0;
            audio_pipeline_reset(&session);
            old_volume=101; volume_retry=false;
            endpoint=next;
        }
        if(buffered && endpoint==OUTPUT_BLUETOOTH && session.output.fd<0) {
            if(!audio_session_open_bt(&session,address,48000)) { failed=true; break; }
            bt_output_set_state(AUDIO_OUTPUT_BT_ACTIVE);
        }
        if(buffered && endpoint!=OUTPUT_BLUETOOTH && !opened &&
                !audio_local_open(&opened,48000,endpoint,pin)) { failed=true; break; }
        if(buffered && !powered && endpoint!=OUTPUT_JACK && endpoint!=OUTPUT_BLUETOOTH) {
            if(!pin(BOARD_AMP_POWER,1) || !delay(s,2000) || !pin(BOARD_AMP_FAULT,0) || !delay(s,1000)) { failed=true; break; }
            powered=true; progress=ms();
        }
        if((opened || session.output.fd>=0) && count && buffered) {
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
                if(atomic_load(&s->cancel) || (!dvd && !sd_catalog_valid(s->catalog,generation)) || (powered && !pin(BOARD_AMP_UNMUTE,1))) { failed=true; break; }
                unmuted=true;
                if(opened) bt_output_set_state(output_state_for(endpoint));
            }
            unsigned frames=count<1024?count:1024; if(frames>capacity-head) frames=capacity-head;
            if(!filtered) {
                if(!audio_pipeline_process(&session,48000,video?PCM_UNSCALED:PCM_QUARTER,endpoint,
                                          buffer+head*2,frames)) { failed=true; break; }
                filtered=frames;
            }
            frames=filtered;
            int n=audio_output_write(&session,session.output.fd>=0,buffer+head*2,frames,volume,muted);
            if(n<0 || (unsigned)n>frames) {
                fprintf(stderr,"SD_OUTPUT_FAIL rc=%d frames=%u endpoint=%u buffered=%u count=%u\n",
                        n,frames,endpoint,buffered,count);
                failed=true; break;
            }
            if(n) {
                music_clip_feed(dvd?RADIO_CD:RADIO_SD,buffer+head*2,(unsigned)n,48000);
                filtered-=(unsigned)n;
                head=(head+(unsigned)n)%capacity; count-=(unsigned)n; played+=(unsigned)n;
                pthread_mutex_lock(&s->lock);
                if(!video && !s->snapshot.playing) { s->snapshot.playing=true; s->started=true; ++s->snapshot.revision; }
                if(s->snapshot.elapsed!=played/48000) { s->snapshot.elapsed=(unsigned)(played/48000); ++s->snapshot.revision; }
                pthread_mutex_unlock(&s->lock);
            }
        }
        if(eof && !count) {
            if(!delay(s,100)) break; /* drain <=4096 frames */
            status=sd_audio_snapshot(s); seek=0;
            if(!video && status.repeat) { fprintf(stderr,"SD_REPEAT item=%u\n",playlist[pos]); goto restart; }
            if(pos+1<track_count) { ++pos; goto restart; }
            finished=true; break;
        }
        uint32_t now=ms();
        if((!video || !video_ready) &&
           (now-progress>idle_limit || (video && now-video_began>video_start_limit))) {
            fprintf(stderr,"SD_PROGRESS_TIMEOUT video=%u ready=%u loaded=%u configured=%u idle_ms=%u total_ms=%u count=%u eof=%u\n",
                    video,video_ready,video_loaded,video_configured,now-progress,now-video_began,count,eof);
            failed=true; break;
        }
        sleep_ms(2);
    }
done:
    if(!audio_session_close_bt(&session)) cleanup_ok=false;
    bt_output_set_state(AUDIO_OUTPUT_NONE);
    audio_pipeline_reset(&session);
    if(!safe()) cleanup_ok=false;
    if(opened && !web_pcm_close()) cleanup_ok=false;
    if(child && !(video?close_video(child,control,pipe_fd):reap(child))) cleanup_ok=false;
    if(control>=0) { close(control); control=-1; }
    if(pipe_fd>=0) close(pipe_fd);
    if(file>=0) { close(file); if(!dvd) sd_catalog_release(s->catalog); }
    free(buffer);
    pthread_mutex_lock(&s->lock); s->snapshot.safe=cleanup_ok;
    s->snapshot.video=false; s->snapshot.failed=failed && !atomic_load(&s->cancel);
    s->snapshot.video_error=video && s->snapshot.failed?
        (runtime_missing?SD_VIDEO_ERROR_RUNTIME:SD_VIDEO_ERROR_PLAYBACK):SD_VIDEO_ERROR_NONE;
    s->snapshot.playing=false; s->snapshot.paused=false; ++s->snapshot.revision;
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
    unsigned dvd=source==RADIO_CD && cd_is_dvd(item)?(item&127u):0;
    unsigned disc_id=(item>>7)&0xffffffu;
    if(source!=RADIO_SD && !dvd) return s->upstream.start(s->upstream.context,source,item,request,now);
    sd_snapshot_t index=sd_catalog_snapshot(s->catalog);
    if(!dvd && (item>>11)!=(index.generation&0x1fffffu)) return false;
    if(dvd && (!s->disc_generation || (atomic_load(s->disc_generation)&0xffffffu)!=disc_id)) return false;
    item=dvd?0:item&(SD_MAX_FILES-1);
    if(s->selected || !s->snapshot.safe || (!dvd && (item>=index.count || (index.state!=SD_READY && index.state!=SD_CANCELLED)))) return false;
    s->generation=dvd?disc_id:index.generation; s->dvd=dvd; s->selected=true; s->stopping=s->reported=false; s->request=request;
    pthread_mutex_lock(&s->lock); s->started=false; s->command_pending=false;
    s->snapshot.item=item; s->snapshot.elapsed=s->snapshot.duration=0; s->snapshot.failed=false;
    s->snapshot.video_error=SD_VIDEO_ERROR_NONE; ++s->snapshot.revision; pthread_mutex_unlock(&s->lock);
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
    bool ok=!s->command_pending && command>=CD_CMD_PAUSE && (command<=CD_CMD_SHUFFLE || command==CD_CMD_VIDEO_SHOW || command==CD_CMD_VIDEO_HIDE || (s->snapshot.video && command>=CD_CMD_VIDEO_PERCENT_FIRST && command<=CD_CMD_VIDEO_PERCENT_LAST)) && s->selected && !s->stopping;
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
