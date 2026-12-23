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
#include "src/platform/video/mpv.h"
#include "src/platform/video/scanout.h"
#include "src/platform/media/local_video.h"
#include <limits.h>
#include <linux/cdrom.h>
#include <sys/ioctl.h>

void *local_video_worker(sd_audio_t *s,video_source_t source)
{
    unsigned dvd=source.kind==VIDEO_DVD?source.disc.title:0;
    unsigned generation=0,observed=0;
    bool video_ready=false,runtime_missing=false,paused=false,eof=false;
    bool failed=false,finished=false,audio_safe,reaped,display_safe,cleanup_ok,error;
    mpv_backend_t backend={0};
    video_error_kind_t video_error=VIDEO_NO_ERROR;
    int native_error=0;
    video_scanout_t scanout={0};
    video_begin(&backend.session,source,++s->video_id);
    video_observe(&backend.session,(video_event_t){.id=s->video_id,.state=VIDEO_PREPARING});
    int file=-1,pipe_fd=-1,control=-1; pid_t child=0;
    uint32_t video_began=0,last_disc_check=media_ms();
    const uint32_t idle_limit=dvd?45000u:15000u;
    const uint32_t video_start_limit=dvd?45000u:30000u;
    unsigned char wire[1152*4]; size_t used=0;
    local_pcm_t pcm;
    if(!local_pcm_init(&pcm,2304)) { video_error=VIDEO_AUDIO_ERROR; failed=true; goto done; }
    video_error=VIDEO_SOURCE_ERROR;
    if(dvd && (atomic_load(s->disc_generation)&0xffffffu)!=s->generation) { failed=true; goto done; }
    file=dvd?open("/dev/sr0",O_RDONLY|O_CLOEXEC|O_NONBLOCK):sd_catalog_open(s->catalog,source.file.index,&generation);
    if(file<0 || (!dvd && generation!=s->generation)) {
        fprintf(stderr,"LOCAL_VIDEO_FAIL phase=media_open dvd=%u errno=%d\n",
                          dvd,file<0?errno:ESTALE);
        native_error=file<0?errno:ESTALE;
        failed=true;
        goto done;
    }
    if(atomic_load(&s->cancel)) { video_error=VIDEO_NO_ERROR; goto done; }
    if(!video_scanout_save(&scanout)) {
        video_error=VIDEO_DISPLAY_ERROR;
        scanout.connector=0;
        failed=true; goto done;
    }
    video_error=VIDEO_NO_ERROR;
    if(!media_decoder(file,true,dvd,0,&pipe_fd,&control,&child)) {
        fprintf(stderr,"LOCAL_VIDEO_FAIL phase=spawn dvd=%u\n",dvd);
        failed=true;
        goto done;
    }
    video_observe(&backend.session,(video_event_t){.id=s->video_id,.state=VIDEO_LOADING,.observed=VIDEO_PROCESS});
    pthread_mutex_lock(&s->lock);
    s->snapshot.session=backend.session.snapshot;
    s->snapshot.video=true; ++s->snapshot.revision;
    pthread_mutex_unlock(&s->lock);
    observed=VIDEO_PROCESS;
    backend.sample_at=pcm.progress=video_began=media_ms();
    while(!atomic_load(&s->cancel)) {
        if(dvd && media_ms()-last_disc_check>=1000) {
            last_disc_check=media_ms();
            if((atomic_load(s->disc_generation)&0xffffffu)!=s->generation || ioctl(file,CDROM_DRIVE_STATUS,CDSL_CURRENT)!=CDS_DISC_OK) { video_error=VIDEO_SOURCE_ERROR; failed=true; break; }
        }
        if(!dvd && !sd_catalog_valid(s->catalog,generation)) { video_error=VIDEO_SOURCE_ERROR; failed=true; break; }
        pthread_mutex_lock(&s->lock);
        bool send_video=s->video_pending && !backend.protocol.pending;
        video_command_t video_cmd=s->video_command;
        if(send_video) s->video_pending=false;
        pthread_mutex_unlock(&s->lock);
        bool flush=false;
        uint32_t now=media_ms();
        unsigned old=backend.session.snapshot.revision;
        if(!mpv_step(&backend,control,now,send_video?&video_cmd:NULL,&flush)) { failed=true; break; }
        video_snapshot_t *state=&backend.session.snapshot;
        if(old!=state->revision) {
            unsigned changed=state->observed^observed;
            observed=state->observed;
            if(changed) pcm.progress=now;
            if(changed&VIDEO_CONFIGURED) fprintf(stderr,"LOCAL_VIDEO_START phase=configured elapsed_ms=%u\n",now-video_began);
            if(changed&VIDEO_OPENED) fprintf(stderr,"LOCAL_VIDEO_START phase=loaded elapsed_ms=%u\n",now-video_began);
            if(changed&VIDEO_RUNNING) fprintf(stderr,"LOCAL_VIDEO_START phase=playing elapsed_ms=%u\n",now-video_began);
            video_ready=(observed&VIDEO_RUNNING)!=0;
            paused=state->state==VIDEO_PAUSED;
            pthread_mutex_lock(&s->lock);
            if(changed&VIDEO_RUNNING) s->started=true;
            s->snapshot.session=*state;
            s->snapshot.elapsed=state->position_s;
            s->snapshot.duration=state->duration_s;
            s->snapshot.playing=video_ready;
            s->snapshot.paused=paused;
            ++s->snapshot.revision;
            pthread_mutex_unlock(&s->lock);
        }
        if(flush) {
            if(!local_pcm_reset(&pcm)) { failed=true; video_error=VIDEO_AUDIO_ERROR; break; }
        }
        if(!eof && pcm.count<=pcm.capacity-1152) {
            ssize_t n=read(pipe_fd,wire+used,1152*4-used);
            if(n>0) {
                if(!(observed&VIDEO_AUDIO_READY)) {
                    video_observe(&backend.session,(video_event_t){.id=s->video_id,
                        .state=backend.session.snapshot.state,.observed=VIDEO_AUDIO_READY});
                    observed|=VIDEO_AUDIO_READY;
                    pthread_mutex_lock(&s->lock);
                    s->snapshot.session=backend.session.snapshot;
                    pthread_mutex_unlock(&s->lock);
                }
                used+=(size_t)n;
                unsigned frames=(unsigned)(used/4);
                /* Keep draining the pipe during pause so mpv can finish a pending
                 * write, process IPC, and report an exit without waiting for Resume. */
                if(!paused) {
                    local_pcm_push(&pcm,wire,frames);
                }
                used%=4; memmove(wire,wire+frames*4,used); pcm.progress=media_ms();
            } else if(n==0) {
                int code=0;
                pid_t ended=waitpid(child,&code,WNOHANG);
                if(ended==child) {
                    child=0;
                    if(used || !video_ready || !WIFEXITED(code) || WEXITSTATUS(code)!=0) {
                        native_error=code;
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
        }
        if(!local_pcm_step(&pcm,s,generation,true,eof)) { video_error=VIDEO_AUDIO_ERROR; failed=true; break; }
        if(eof && !pcm.count) { finished=media_delay(s,100); break; }
        now=media_ms();
        if(!video_ready && (now-pcm.progress>idle_limit || now-video_began>video_start_limit)) {
            fprintf(stderr,"SD_PROGRESS_TIMEOUT video=1 ready=0 loaded=%u configured=%u total_ms=%u\n",
                !!(observed&VIDEO_OPENED),!!(observed&VIDEO_CONFIGURED),now-video_began);
            native_error=ETIMEDOUT; failed=true; break;
        }
        media_sleep(2);
    }
done:
    audio_safe=local_pcm_close(&pcm);
    reaped=!child || mpv_close(child,control,pipe_fd);
    if(control>=0) close(control);
    if(pipe_fd>=0) close(pipe_fd);
    display_safe=!scanout.connector || (reaped && video_scanout_restore(&scanout));
    if(!display_safe) video_error=VIDEO_DISPLAY_ERROR;
    cleanup_ok=audio_safe && reaped && display_safe;
    if(file>=0) { close(file); if(!dvd) sd_catalog_release(s->catalog); }
    error=failed && !atomic_load(&s->cancel);
    if(error && !video_error) video_error=runtime_missing?VIDEO_RUNTIME_ERROR:VIDEO_PROCESS_ERROR;
    video_observe(&backend.session,(video_event_t){.id=s->video_id,.state=VIDEO_STOPPING,
        .outcome=finished?VIDEO_FINISHED:VIDEO_CANCELLED,.error=video_error,.native_code=native_error});
    video_observe(&backend.session,(video_event_t){.id=s->video_id,.state=cleanup_ok?VIDEO_RELEASING:VIDEO_UNCERTAIN,
        .released=(audio_safe?VIDEO_RELEASE_AUDIO:0)|(reaped?VIDEO_RELEASE_PROCESS:0)|
            (display_safe?VIDEO_RELEASE_DISPLAY:0)});
    pthread_mutex_lock(&s->lock);
    s->snapshot.safe=cleanup_ok;
    s->snapshot.session=backend.session.snapshot;
    s->snapshot.video=false; s->snapshot.failed=error;
    s->snapshot.video_error=error?(runtime_missing?SD_VIDEO_ERROR_RUNTIME:SD_VIDEO_ERROR_PLAYBACK):SD_VIDEO_ERROR_NONE;
    s->snapshot.playing=false; s->snapshot.paused=false; ++s->snapshot.revision;
    pthread_mutex_unlock(&s->lock);
    fprintf(stderr,"SD_AUDIO_CLEANUP safe=%u failed=%u end=%u\n",cleanup_ok,failed,finished);
    atomic_store(&s->done,true); return NULL;
}
bool sd_video_command(void *ctx,video_command_t command)
{
    sd_audio_t *s=ctx;
    pthread_mutex_lock(&s->lock);
    bool ok=s->snapshot.video && !atomic_load(&s->cancel) && video_accepts(&s->snapshot.session,command) &&
        command.action!=VIDEO_STOP && command.action!=VIDEO_BACK &&
        (!s->video_pending || (command.action==VIDEO_SEEK_PERCENT && s->video_command.action==VIDEO_SEEK_PERCENT));
    if(ok) { s->video_command=command; s->video_pending=true; }
    pthread_mutex_unlock(&s->lock);
    return ok;
}
