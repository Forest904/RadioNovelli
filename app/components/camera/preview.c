#define _POSIX_C_SOURCE 200809L
#include "components/camera/camera.h"
#include <errno.h>
#include <fcntl.h>
#include <poll.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/ioctl.h>
#include <sys/mman.h>
#include <linux/videodev2.h>
#include <unistd.h>

static volatile sig_atomic_t stopped;
static void stop(int sig) { (void)sig; stopped=1; }
static int xioctl(int fd,unsigned long op,void *arg)
{ int r; do { r=ioctl(fd,op,arg); } while(r<0 && errno==EINTR && !stopped); return r; }
static int write_all(int fd,const void *data,size_t size)
{
    const char *p=data;
    while(size) { ssize_t n=write(fd,p,size); if(n<0 && errno==EINTR) continue;
        if(n<=0) return -1;
        p+=n; size-=(size_t)n;
    }
    return 0;
}
static int save_raw(const char *name,const void *pixels)
{
    char path[512];
    snprintf(path,sizeof(path),"%s/%s",cam_state_path(),name);
    int fd=open(path,O_CREAT|O_TRUNC|O_WRONLY|O_CLOEXEC,0600);
    if(fd<0) return -1;
    int result=write_all(fd,pixels,CAM_BYTES);
    return close(fd) || result;
}
int main(int argc,char **argv)
{
    if(argc!=3) return 2;
    struct sigaction sa={.sa_handler=stop}; sigaction(SIGTERM,&sa,NULL); sigaction(SIGINT,&sa,NULL);
    int fd=open(argv[1],O_RDWR|O_CLOEXEC|O_NONBLOCK); if(fd<0) return 1;
    int result=0;
    struct v4l2_format fmt={.type=V4L2_BUF_TYPE_VIDEO_CAPTURE};
    fmt.fmt.pix.width=CAM_WIDTH; fmt.fmt.pix.height=CAM_HEIGHT;
    fmt.fmt.pix.pixelformat=V4L2_PIX_FMT_UYVY; fmt.fmt.pix.field=V4L2_FIELD_NONE;
    if(xioctl(fd,VIDIOC_S_FMT,&fmt)<0 || fmt.fmt.pix.width!=CAM_WIDTH ||
       fmt.fmt.pix.height!=CAM_HEIGHT || fmt.fmt.pix.bytesperline!=CAM_WIDTH*2 || fmt.fmt.pix.pixelformat!=V4L2_PIX_FMT_UYVY) goto fail;
    struct v4l2_requestbuffers req={.count=4,.type=V4L2_BUF_TYPE_VIDEO_CAPTURE,.memory=V4L2_MEMORY_MMAP};
    if(xioctl(fd,VIDIOC_REQBUFS,&req)<0 || req.count<2 || req.count>4) goto fail;
    void *buffers[4]={0}; size_t sizes[4]={0}; unsigned mapped=0;
    for(unsigned i=0;i<req.count;i++) {
        struct v4l2_buffer b={.type=req.type,.memory=req.memory,.index=i};
        if(xioctl(fd,VIDIOC_QUERYBUF,&b)<0) goto unmap;
        sizes[i]=b.length; buffers[i]=mmap(NULL,b.length,PROT_READ|PROT_WRITE,MAP_SHARED,fd,b.m.offset);
        if(buffers[i]==MAP_FAILED) { buffers[i]=NULL; goto unmap; }
        mapped++;
        if(xioctl(fd,VIDIOC_QBUF,&b)<0) goto unmap;
    }
    enum v4l2_buf_type type=V4L2_BUF_TYPE_VIDEO_CAPTURE;
    if(xioctl(fd,VIDIOC_STREAMON,&type)<0) goto unmap;
    uint64_t stream_start=cam_now(), last_probe=stream_start, last_report=stream_start;
    unsigned poll_timeouts=0, dq_empty=0, seq=0;
    char stream_path[512];
    snprintf(stream_path,sizeof(stream_path),"%s/preview.stream",cam_state_path());
    int stream_marker=open(stream_path,O_WRONLY|O_CREAT|O_TRUNC|O_CLOEXEC,0600);
    if(stream_marker<0) { result=1; goto streamoff; }
    if(close(stream_marker)<0) { result=1; goto streamoff; }
    fprintf(stderr,"CAM_PREVIEW_STREAM ms=%llu buffers=%u format=%ux%u bytes=%u\n",
        (unsigned long long)stream_start,req.count,fmt.fmt.pix.width,
        fmt.fmt.pix.height,fmt.fmt.pix.sizeimage);
    uint16_t *small=malloc(CAM_PREVIEW_BYTES);
    uint8_t *first=malloc(CAM_BYTES);
    if(!first || !small) { free(first); free(small); result=1; goto streamoff; }
    char shot[512];
    snprintf(shot,sizeof(shot),"%s/preview.shot",cam_state_path());
    uint64_t emitted=0, requested=0;
    unsigned recycled=0, valid=0;
    while(!stopped && access(argv[2],F_OK)!=0) {
        struct pollfd p={.fd=fd,.events=POLLIN};
        int ready=poll(&p,1,500);
        if(ready<0 && errno==EINTR) continue;
        if(ready<0) { result=1; break; }
        uint64_t now=cam_now();
        if(!ready) poll_timeouts++;
        /* A nonblocking DQ also tests drivers that miss a poll wakeup. */
        if(!ready && now-last_probe<1000) continue;
        last_probe=now;
        if(!seq && now-last_report>=2000) {
            fprintf(stderr,"CAM_PREVIEW_WAIT ms=%llu elapsed_ms=%llu poll_timeouts=%u dq_empty=%u revents=0x%x\n",
                (unsigned long long)now,(unsigned long long)(now-stream_start),
                poll_timeouts,dq_empty,p.revents);
            last_report=now;
        }
        struct v4l2_buffer b={.type=type,.memory=V4L2_MEMORY_MMAP};
        if(xioctl(fd,VIDIOC_DQBUF,&b)<0) { if(errno==EAGAIN) { dq_empty++; continue; } result=1; break; }
        if(b.index>=mapped || sizes[b.index]<CAM_BYTES || b.bytesused<CAM_BYTES) { result=1; break; }
        if(!seq) fprintf(stderr,"CAM_PREVIEW_BUFFER ms=%llu first_elapsed_ms=%llu index=%u bytes=%u flags=0x%x\n",
            (unsigned long long)cam_now(),(unsigned long long)(cam_now()-stream_start),
            b.index,b.bytesused,b.flags);
        if(!requested) {
            int request=open(shot,O_RDONLY|O_CLOEXEC);
            if(request>=0) {
                ssize_t bytes=read(request,&requested,sizeof(requested));
                close(request);
                if(bytes!=(ssize_t)sizeof(requested) || !requested) { result=1; break; }
            } else if(errno!=ENOENT) { result=1; break; }
        }
        if(!(b.flags & V4L2_BUF_FLAG_ERROR)) {
            if(!valid) memcpy(first,buffers[b.index],CAM_BYTES);
            if(valid<10) valid++;
            uint64_t stamp=(uint64_t)b.timestamp.tv_sec*1000+b.timestamp.tv_usec/1000;
            bool known_exposure=(b.flags & V4L2_BUF_FLAG_TIMESTAMP_MASK)==V4L2_BUF_FLAG_TIMESTAMP_MONOTONIC &&
                (b.flags & V4L2_BUF_FLAG_TSTAMP_SRC_MASK)==V4L2_BUF_FLAG_TSTAMP_SRC_SOE && stamp && stamp<=cam_now();
            /* EOF/unknown clocks cannot date exposure. A buffer returned to the
             * driver after the request cannot still contain its queued old frame. */
            if(requested && valid>=10 && (known_exposure ? stamp>requested : (recycled & (1u<<b.index))!=0)) {
                if(unlink(shot) || save_raw("first.uyvy",first) ||
                   save_raw("last.uyvy",buffers[b.index])) result=1;
                else {
                    char done[512];
                    snprintf(done,sizeof(done),"%s/preview.captured",cam_state_path());
                    int mark=open(done,O_WRONLY|O_CREAT|O_EXCL|O_CLOEXEC,0600);
                    if(mark<0 || close(mark)) result=1;
                    fprintf(stderr,"CAM_STREAM_SHOT seq=%u request_ms=%llu buffer_ms=%llu picked_ms=%llu flags=0x%x\n",
                        b.sequence,(unsigned long long)requested,(unsigned long long)stamp,
                        (unsigned long long)now,b.flags);
                }
                if(result) break;
                requested=0;
                recycled=0;
            }
        }
        if(requested) recycled|=1u<<b.index;
        if(seq>=3 && now-emitted>=65) {
            cam_preview_convert(buffers[b.index],small);
            char tmp[512],out[512]; snprintf(tmp,sizeof(tmp),"%s/preview.tmp",cam_state_path());
            snprintf(out,sizeof(out),"%s/preview.rgb",cam_state_path());
            int image=open(tmp,O_WRONLY|O_CREAT|O_TRUNC|O_CLOEXEC,0600);
            uint32_t number=seq+1;
            if(image<0) { result=1; break; }
            int saved=write_all(image,&number,sizeof(number)) || write_all(image,small,CAM_PREVIEW_BYTES);
            if(close(image)) saved=1;
            if(saved || rename(tmp,out)) { result=1; break; }
            emitted=cam_now();
        }
        seq++;
        if(xioctl(fd,VIDIOC_QBUF,&b)<0) { result=1; break; }
    }
    free(first); free(small);
streamoff:
    if(xioctl(fd,VIDIOC_STREAMOFF,&type)<0) result=1;
    fprintf(stderr,"CAM_PREVIEW_EXIT ms=%llu result=%d stopped=%d seq=%u poll_timeouts=%u dq_empty=%u\n",
        (unsigned long long)cam_now(),result,(int)stopped,seq,poll_timeouts,dq_empty);
    for(unsigned i=0;i<mapped;i++) munmap(buffers[i],sizes[i]);
    close(fd); return result;
unmap:
    for(unsigned i=0;i<mapped;i++) munmap(buffers[i],sizes[i]);
fail:
    close(fd); return 1;
}
