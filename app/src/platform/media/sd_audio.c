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
#include "src/platform/workers/thread_reap.h"
#include "src/services/media/sd_decode.h"
static void order(unsigned *list,unsigned count,unsigned first,bool shuffle)
{
    for(unsigned i=0;i<count;++i) list[i]=i;
    if(!shuffle) return;
    list[first]=0; list[0]=first;
    uint32_t seed=media_ms()|1;
    for(unsigned i=count;i>2;--i) { seed^=seed<<13; seed^=seed>>17; seed^=seed<<5; unsigned j=1+seed%(i-1),tmp=list[i-1]; list[i-1]=list[j]; list[j]=tmp; }
}
static void *worker(void *context)
{
    sd_audio_t *s=context; unsigned playlist[SD_MAX_FILES];
    sd_snapshot_t index=sd_catalog_snapshot(s->catalog); sd_play_snapshot_t status=sd_audio_snapshot(s);
    unsigned pos=0,generation=0,track_count=0,sequence[SD_MAX_FILES];
    if(s->dvd) return local_video_worker(s,(video_source_t){.kind=VIDEO_DVD,.disc={s->dvd,s->generation}});
    pthread_mutex_lock(&s->catalog->lock);
    if(s->catalog->snapshot.generation==s->generation && status.item<index.count) {
        if(s->catalog->items[status.item].kind==SD_VIDEO_FILE) {
            pthread_mutex_unlock(&s->catalog->lock);
            return local_video_worker(s,(video_source_t){.kind=VIDEO_FILE,.file={status.item,s->generation}});
        }
        for(unsigned i=0;i<index.count;++i) {
            if(s->catalog->items[i].kind!=SD_AUDIO_FILE) continue;
            if(i==status.item) pos=track_count;
            sequence[track_count++]=i;
        }
    }
    pthread_mutex_unlock(&s->catalog->lock);
    uint64_t seek=0;
    if(track_count) order(playlist,track_count,pos,status.shuffle);
    if(status.shuffle) pos=0;
    bool failed=false,cleanup_ok=true,paused=false,eof=false,finished=false;
    int file=-1,pipe_fd=-1,control=-1; pid_t child=0;
    unsigned char wire[sizeof(web_packet_t)+1152*4]; size_t used=0;
    local_pcm_t pcm;
    if(!local_pcm_init(&pcm,96000) || !track_count) { failed=true; goto done; }
restart:
    if(!local_pcm_reset(&pcm)) { failed=true; goto done; }
    if(child && !media_reap(child)) { cleanup_ok=false; failed=true; goto done; }
    child=0;
    if(pipe_fd>=0) close(pipe_fd);
    pipe_fd=-1;
    if(file>=0) { close(file); sd_catalog_release(s->catalog); }
    used=0; eof=false; pcm.played=seek;
    file=sd_catalog_open(s->catalog,sequence[playlist[pos]],&generation);
    if(file<0 || generation!=s->generation || !media_decoder(file,false,0,seek,&pipe_fd,&control,&child)) {
        failed=true; goto done;
    }
    pthread_mutex_lock(&s->lock);
    s->snapshot.item=sequence[playlist[pos]]; s->snapshot.video=false;
    s->snapshot.elapsed=(unsigned)(seek/48000); s->snapshot.duration=0; ++s->snapshot.revision;
    pthread_mutex_unlock(&s->lock);
    pcm.progress=media_ms();
    fprintf(stderr,"SD_PLAY item=%u video=0 dvd=0 seek_frames=%llu ms=%u\n",
            sequence[playlist[pos]],(unsigned long long)seek,pcm.progress);
    while(!atomic_load(&s->cancel)) {
        if(!sd_catalog_valid(s->catalog,generation)) { failed=true; break; }
        pthread_mutex_lock(&s->lock);
        bool has=s->command_pending; cd_command_t command=s->command; s->command_pending=false;
        pthread_mutex_unlock(&s->lock);
        if(has) {
            fprintf(stderr,"SD_ACTION command=%u\n",command);
            if(command==CD_CMD_PAUSE || command==CD_CMD_RESUME) {
                paused=command==CD_CMD_PAUSE;
                if(!local_pcm_reset(&pcm)) { failed=true; break; }
                pcm.unmuted=false;
                pthread_mutex_lock(&s->lock); s->snapshot.paused=paused; ++s->snapshot.revision; pthread_mutex_unlock(&s->lock);
                if(!paused) { seek=pcm.played; goto restart; }
            } else if(command==CD_CMD_REPEAT || command==CD_CMD_SHUFFLE) {
                pthread_mutex_lock(&s->lock);
                if(command==CD_CMD_REPEAT) s->snapshot.repeat=!s->snapshot.repeat;
                else { s->snapshot.shuffle=!s->snapshot.shuffle; unsigned selected_pos=playlist[pos]; order(playlist,track_count,selected_pos,s->snapshot.shuffle); pos=s->snapshot.shuffle?0:selected_pos; }
                ++s->snapshot.revision; pthread_mutex_unlock(&s->lock);
            } else if(command==CD_CMD_PREVIOUS || command==CD_CMD_NEXT || command==CD_CMD_SEEK_BACK || command==CD_CMD_SEEK_FORWARD) {
                seek=0;
                if(command==CD_CMD_PREVIOUS && pos) --pos;
                if(command==CD_CMD_NEXT && pos+1<track_count) ++pos;
                if(command==CD_CMD_SEEK_BACK) seek=pcm.played>480000?pcm.played-480000:0;
                if(command==CD_CMD_SEEK_FORWARD) { status=sd_audio_snapshot(s); seek=pcm.played+480000; if(status.duration && seek>=(uint64_t)status.duration*48000) seek=(uint64_t)status.duration*48000; }
                goto restart;
            }
        }
        if(paused) { pcm.progress=media_ms(); media_sleep(10); continue; }
        if(!eof && pcm.count<=pcm.capacity-1152) {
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
                    local_pcm_push(&pcm,wire+sizeof(p),p.frames); used=0; pcm.progress=media_ms();
                } else if(p.kind!=WEB_PACKET_PCM) {
                    fprintf(stderr,"SD_PACKET_FAIL kind=%u rate=%u frames=%u used=%zu\n",p.kind,p.rate,p.frames,used);
                    failed=true; break;
                }
            }
        }
        uint64_t before=pcm.played;
        if(!local_pcm_step(&pcm,s,generation,false,eof)) { failed=true; break; }
        if(pcm.played!=before) {
            pthread_mutex_lock(&s->lock);
            if(!s->snapshot.playing) { s->snapshot.playing=true; s->started=true; ++s->snapshot.revision; }
            if(s->snapshot.elapsed!=pcm.played/48000) {
                s->snapshot.elapsed=(unsigned)(pcm.played/48000); ++s->snapshot.revision;
            }
            pthread_mutex_unlock(&s->lock);
        }
        if(eof && !pcm.count) {
            if(!media_delay(s,100)) break;
            status=sd_audio_snapshot(s); seek=0;
            if(status.repeat) { fprintf(stderr,"SD_REPEAT item=%u\n",playlist[pos]); goto restart; }
            if(pos+1<track_count) { ++pos; goto restart; }
            finished=true; break;
        }
        if(media_ms()-pcm.progress>15000) { failed=true; break; }
        media_sleep(2);
    }
done:
    if(!local_pcm_close(&pcm)) cleanup_ok=false;
    if(child && !media_reap(child)) cleanup_ok=false;
    if(pipe_fd>=0) close(pipe_fd);
    if(file>=0) { close(file); sd_catalog_release(s->catalog); }
    pthread_mutex_lock(&s->lock);
    s->snapshot.safe=cleanup_ok; s->snapshot.failed=failed && !atomic_load(&s->cancel);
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
    pthread_mutex_lock(&s->lock); s->started=false; s->command_pending=false; s->video_pending=false;
    s->snapshot.session=(video_snapshot_t){0};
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
    bool ok=!s->snapshot.video && !s->command_pending && command>=CD_CMD_PAUSE &&
        command<=CD_CMD_SHUFFLE && s->selected && !s->stopping;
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
