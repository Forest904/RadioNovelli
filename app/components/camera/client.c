#define _GNU_SOURCE
#include "components/camera/client.h"
#include "src/platform/workers/thread_reap.h"
#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/socket.h>
#include <sys/un.h>
#include <time.h>
#include <unistd.h>
static bool transfer(int fd,void *p,size_t n,bool send_data)
{
    char *b=p;
    while(n) { ssize_t k=send_data?send(fd,b,n,MSG_NOSIGNAL):recv(fd,b,n,0); if(k<=0) return false; b+=k; n-=(size_t)k; }
    return true;
}
static bool rpc(cam_request_t r,cam_snapshot_t *s,uint16_t *rgb,uint32_t *frame_number,uint8_t *orientation)
{
    int fd=socket(AF_UNIX,SOCK_STREAM|SOCK_CLOEXEC,0); if(fd<0) return false;
    struct timeval t={.tv_sec=2}; setsockopt(fd,SOL_SOCKET,SO_RCVTIMEO,&t,sizeof(t)); setsockopt(fd,SOL_SOCKET,SO_SNDTIMEO,&t,sizeof(t));
    struct sockaddr_un addr={.sun_family=AF_UNIX}; snprintf(addr.sun_path,sizeof(addr.sun_path),"%s",cam_socket_path());
    bool ok=!connect(fd,(void *)&addr,sizeof(addr)) && transfer(fd,&r,sizeof(r),true) && transfer(fd,s,sizeof(*s),false) &&
        (s->protocol==CAM_PROTOCOL ||
         (s->protocol==CAM_PROTOCOL_V2 && (r.op==CAM_FEATURES || r.protocol==CAM_PROTOCOL_V2)) ||
         (s->protocol==CAM_FEATURE_THUMB && r.op==CAM_FEATURES && r.id==CAM_THUMB)) &&
        s->count<=CAM_MAX;
    if(ok && (r.op==CAM_LOAD || r.op==CAM_THUMB)) {
        uint32_t n=0,expected=r.op==CAM_THUMB?CAM_THUMB_BYTES:CAM_BYTES;
        ok=rgb && transfer(fd,&n,sizeof(n),false) &&
            ((n==expected && transfer(fd,rgb,n,false)) || (!n && frame_number && r.op==CAM_LOAD));
        if(ok && frame_number) *frame_number=n;
    }
    if(ok && r.op==CAM_PREVIEW_FRAME) {
        uint32_t n=0,sequence=0;
        ok=transfer(fd,&n,sizeof(n),false) && (n==0 || (n==CAM_PREVIEW_BYTES+sizeof(sequence) && rgb &&
            transfer(fd,&sequence,sizeof(sequence),false) && transfer(fd,rgb,CAM_PREVIEW_BYTES,false)));
        if(ok && frame_number) *frame_number=n?sequence:0;
    }
    if(ok && r.protocol==CAM_PROTOCOL_V2)
        ok=orientation && transfer(fd,orientation,CAM_MAX,false);
    close(fd); return ok;
}
static void *worker(void *arg)
{
    camera_client_t *c=arg; cam_snapshot_t s={0},previous={0};
    cam_pixels_t *pixels=calloc(1,sizeof(*pixels)); uint16_t *scratch=malloc(CAM_BYTES);
    if(!pixels || !scratch) { free(pixels); free(scratch); return NULL; }
    uint32_t selected=0,preview_number=0;
    uint32_t thumbnail_ids[CAM_MAX]={0};
    uint64_t thumbnail_times[CAM_MAX]={0};
    bool extended=false,features_known=false,fast_thumbs=false;
    uint8_t orientation[CAM_MAX]={0};
    for(;;) {
        pthread_mutex_lock(&c->mutex);
        bool preview=previous.state==CAM_PREVIEW || (extended &&
            (previous.state==CAM_CAPTURE || previous.state==CAM_SAVE));
        bool end=c->stop;
        cam_request_t r={CAM_PROTOCOL,preview?CAM_PREVIEW_FRAME:CAM_STATUS,0,0};
        if(c->queued) { r=c->command; c->queued=false; }
        pthread_mutex_unlock(&c->mutex);
        if(end) break;
        if(!features_known) {
            cam_snapshot_t features;
            features_known=rpc((cam_request_t){CAM_PROTOCOL,CAM_FEATURES,CAM_THUMB,0},
                               &features,NULL,NULL,NULL);
            fast_thumbs=features_known && features.protocol==CAM_FEATURE_THUMB;
            extended=fast_thumbs || (features_known && features.protocol==CAM_PROTOCOL_V2);
        }
        r.protocol=extended?CAM_PROTOCOL_V2:CAM_PROTOCOL;
        uint32_t frame_number=0;
        bool ok=rpc(r,&s,r.op==CAM_LOAD?scratch:r.op==CAM_PREVIEW_FRAME?pixels->preview:NULL,
            &frame_number,orientation);
        if(ok && r.op==CAM_PREVIEW_FRAME && frame_number) {
            for(unsigned y=0;y<CAM_PREVIEW_H;y++)
                for(unsigned x=0;x<CAM_PREVIEW_W/2;x++) {
                    unsigned left=y*CAM_PREVIEW_W+x;
                    unsigned right=y*CAM_PREVIEW_W+CAM_PREVIEW_W-1-x;
                    uint16_t value=pixels->preview[left];
                    pixels->preview[left]=pixels->preview[right];
                    pixels->preview[right]=value;
                }
        }
        bool capabilities_changed=pixels->advanced_gallery!=extended;
        pixels->advanced_gallery=extended;
        if(ok) s.protocol=CAM_PROTOCOL;
        bool changed=capabilities_changed || (r.op!=CAM_STATUS && r.op!=CAM_PREVIEW_FRAME) ||
            s.revision!=previous.revision || s.state!=previous.state || s.safe!=previous.safe;
        if(r.op==CAM_PREVIEW_FRAME && frame_number && frame_number!=preview_number) changed=true;
        if(r.op==CAM_PREVIEW_FRAME && ok && preview_number!=frame_number) changed=true;
        if(r.op==CAM_PREVIEW_FRAME && ok) preview_number=frame_number;
        if(!ok) {
            s=previous; s.state=CAM_ERROR; s.safe=0; s.error=1;
            snprintf(s.message,sizeof(s.message),"Servizio camera non disponibile; verifica richiesta"); changed=true;
        } else {
            if(r.op==CAM_LOAD) {
                if(frame_number) {
                    memcpy(pixels->full,scratch,CAM_BYTES);
                    selected=r.id;
                } else {
                    s.error=1;
                    snprintf(s.message,sizeof(s.message),"Foto non disponibile o non verificabile");
                }
            }
            if(s.completed!=previous.completed && s.selected) {
                cam_snapshot_t ignored; cam_request_t load={CAM_PROTOCOL,CAM_LOAD,s.selected,0};
                if(extended && s.state==CAM_PREVIEW) selected=s.selected;
                else if(rpc(load,&ignored,pixels->full,NULL,NULL)) selected=s.selected;
                else { s.error=1; snprintf(s.message,sizeof(s.message),"Foto salvata ma anteprima non leggibile"); }
            }
            for(unsigned i=0;i<s.count;i++) {
                if(thumbnail_ids[i]==s.records[i].id &&
                   thumbnail_times[i]==s.records[i].monotonic_ms) continue;
                if(thumbnail_ids[i]) {
                    memset(pixels->thumbs[i],0,CAM_THUMB_BYTES);
                    thumbnail_ids[i]=0;
                    changed=true;
                }
            }
            /* Preview has a strict client lease. Fetch at most one thumbnail
             * per idle iteration, using the full image only with old helpers. */
            if(s.state!=CAM_PREVIEW && s.state!=CAM_CAPTURE && s.state!=CAM_SAVE) {
                for(unsigned i=0;i<s.count;i++) {
                    if(thumbnail_ids[i]) continue;
                    uint64_t began=cam_now();
                    cam_snapshot_t ignored;
                    cam_request_t load={CAM_PROTOCOL,fast_thumbs?CAM_THUMB:CAM_LOAD,s.records[i].id,0};
                    if(rpc(load,&ignored,fast_thumbs?pixels->thumbs[i]:scratch,NULL,NULL)) {
                        if(!fast_thumbs) cam_thumbnail(scratch,pixels->thumbs[i]);
                        thumbnail_ids[i]=s.records[i].id;
                        thumbnail_times[i]=s.records[i].monotonic_ms;
                        changed=true;
                    } else memset(pixels->thumbs[i],0,CAM_THUMB_BYTES);
                    fprintf(stderr,"CAM_CLIENT thumbnail=%u elapsed_ms=%llu state=%u\n",s.records[i].id,
                        (unsigned long long)(cam_now()-began),s.state);
                    break;
                }
            }
        }
        bool loading=false;
        for(unsigned i=0;i<s.count;i++)
            if(thumbnail_ids[i]!=s.records[i].id) { loading=true; break; }
        if(pixels->gallery_loading!=loading) {
            pixels->gallery_loading=loading;
            changed=true;
        }
        bool orientation_changed=memcmp(pixels->orientation,orientation,CAM_MAX)!=0;
        if(orientation_changed) {
            memcpy(pixels->orientation,orientation,CAM_MAX);
            changed=true;
        }
        s.selected=selected;
        if(changed) {
            pthread_mutex_lock(&c->mutex); c->pending=s; c->pending_preview_number=preview_number;
            if(ok && r.op==CAM_PREVIEW_FRAME && !orientation_changed && !capabilities_changed &&
               s.revision==previous.revision && s.completed==previous.completed) {
                memcpy(c->pending_pixels.preview,pixels->preview,CAM_PREVIEW_BYTES);
            } else {
                memcpy(&c->pending_pixels,pixels,sizeof(*pixels));
                c->pending_gallery=true;
            }
            c->changed=true;
            if(r.op!=CAM_STATUS && r.op!=CAM_PREVIEW_FRAME && ok)
                c->acknowledged=r.request;
            pthread_mutex_unlock(&c->mutex);
        }
        previous=s;
        struct timespec pause={0,preview || s.state==CAM_PREVIEW?65000000:150000000}; nanosleep(&pause,NULL);
    }
    free(pixels); free(scratch); return NULL;
}
camera_client_t *camera_client_start(void)
{
    camera_client_t *c=calloc(1,sizeof(*c)); if(!c) return NULL;
    pthread_mutex_init(&c->mutex,NULL);
    snprintf(c->status.message,sizeof(c->status.message),"Connessione al servizio camera");
    if(pthread_create(&c->thread,NULL,worker,c)) { pthread_mutex_destroy(&c->mutex); free(c); return NULL; }
    c->running=true; return c;
}
bool camera_client_command(camera_client_t *c,unsigned op,unsigned id)
{
    if(!c) return false;
    pthread_mutex_lock(&c->mutex);
    /* Leaving the page may stop preview, but must not replace final cleanup. */
    bool ok=!c->queued || op==CAM_FINISH || op==CAM_CANCEL ||
        (op==CAM_PREVIEW_STOP &&
         (c->command.op==CAM_PREVIEW_START || c->command.op==CAM_PREVIEW_STOP));
    if(ok) { c->command=(cam_request_t){CAM_PROTOCOL,op,id,++c->serial}; c->queued=true; }
    pthread_mutex_unlock(&c->mutex); return ok;
}
bool camera_client_poll(camera_client_t *c)
{
    if(!c) return false;
    pthread_mutex_lock(&c->mutex); bool changed=c->changed;
    if(changed) { c->status=c->pending; c->preview_number=c->pending_preview_number;
        if(c->pending_gallery) memcpy(&c->pixels,&c->pending_pixels,sizeof(c->pixels));
        else memcpy(c->pixels.preview,c->pending_pixels.preview,CAM_PREVIEW_BYTES);
        c->pending_gallery=false; c->changed=false; }
    pthread_mutex_unlock(&c->mutex); return changed;
}
bool camera_client_command_pending(camera_client_t *c)
{
    if(!c) return false;
    pthread_mutex_lock(&c->mutex);
    bool pending=c->queued || c->acknowledged!=c->serial;
    pthread_mutex_unlock(&c->mutex);
    return pending;
}
bool camera_client_busy(const camera_client_t *c)
{ return c && (c->status.state==CAM_CAPTURE || c->status.state==CAM_SAVE); }
bool camera_client_quiesce(camera_client_t *c,bool final)
{
    if(!c) return true;
    bool must_finish=final || camera_client_busy(c);
    if(must_finish || c->status.state==CAM_PREVIEW) {
        if(!camera_client_command(c,final?CAM_FINISH:must_finish?CAM_CANCEL:CAM_PREVIEW_STOP,0)) return false;
    }
    uint64_t end=cam_now()+45000;
    pthread_mutex_lock(&c->mutex); uint32_t expected=c->serial; pthread_mutex_unlock(&c->mutex);
    do {
        camera_client_poll(c);
        pthread_mutex_lock(&c->mutex); bool queued=c->queued || c->acknowledged<expected; pthread_mutex_unlock(&c->mutex);
        if(!queued && !camera_client_busy(c) && c->status.safe && (!must_finish || c->status.state==CAM_FINISHED || c->status.state==CAM_BLOCKED)) return true;
        struct timespec pause={0,100000000}; nanosleep(&pause,NULL);
    } while(cam_now()<end);
    return false;
}
bool camera_client_close(camera_client_t *c)
{
    if(!c) return true;
    pthread_mutex_lock(&c->mutex); c->stop=true; pthread_mutex_unlock(&c->mutex);
    if(c->running && !radio_thread_reap(c->thread,5000)) {
        fprintf(stderr,"CAMERA_CLIENT_CLOSE release=uncertain\n");
        return false;
    }
    pthread_mutex_destroy(&c->mutex); free(c); return true;
}
