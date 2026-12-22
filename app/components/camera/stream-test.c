/* Exercise the actual preview worker and its mmap buffers without a device. */
#define _GNU_SOURCE
#include "components/camera/camera.h"
#include <assert.h>
#include <fcntl.h>
#include <linux/videodev2.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

int preview_main(int argc,char **argv);
static unsigned sequence,trigger,stop_after;
static bool known;
static uint64_t accepted;
static unsigned char raw[CAM_BYTES];

int __wrap_ioctl(int fd,unsigned long op,...)
{
    va_list args;
    va_start(args,op);
    void *arg=va_arg(args,void *);
    va_end(args);
    struct v4l2_buffer *b=arg;
    if(op==VIDIOC_S_FMT) {
        struct v4l2_format *fmt=arg;
        fmt->fmt.pix.bytesperline=CAM_WIDTH*2;
    } else if(op==VIDIOC_QUERYBUF) {
        b->length=CAM_BYTES;
        b->m.offset=b->index*CAM_BYTES;
    } else if(op==VIDIOC_DQBUF) {
        ++sequence;
        assert(sequence<32);
        b->index=(sequence-1)%4;
        b->bytesused=CAM_BYTES;
        b->sequence=sequence;
        memset(raw,sequence,sizeof(raw));
        assert(pwrite(fd,raw,sizeof(raw),b->index*CAM_BYTES)==CAM_BYTES);
        if(sequence==stop_after) {
            FILE *f=fopen("preview.stop","w");
            assert(f && !fclose(f));
        }
        if(sequence==trigger) {
            accepted=cam_now()-20;
            FILE *f=fopen("preview.shot","wb");
            assert(f && fwrite(&accepted,sizeof(accepted),1,f)==1 && !fclose(f));
        }
        if(known) {
            uint64_t t=sequence<=trigger+1?accepted:accepted+1;
            b->timestamp.tv_sec=t/1000;
            b->timestamp.tv_usec=t%1000*1000;
            b->flags=V4L2_BUF_FLAG_TIMESTAMP_MONOTONIC|V4L2_BUF_FLAG_TSTAMP_SRC_SOE;
        }
        if(sequence==trigger+2) b->flags|=V4L2_BUF_FLAG_ERROR;
    } else {
        assert(op==VIDIOC_REQBUFS || op==VIDIOC_STREAMON || op==VIDIOC_STREAMOFF || op==VIDIOC_QBUF);
    }
    return 0;
}

int main(void)
{
    char dir[]="/tmp/radio-camera-stream-XXXXXX";
    assert(mkdtemp(dir) && !chdir(dir) && !setenv("CAM_TEST_STATE",".",1));
    int fd=open("video",O_CREAT|O_RDWR,0600);
    assert(fd>=0 && !ftruncate(fd,CAM_BYTES*4) && !close(fd));
    for(unsigned i=0;i<3;i++) {
        trigger=i==0?1:12;
        known=i!=2;
        sequence=0;
        unsigned expected=i==0?11:i==1?15:16;
        stop_after=expected+3;
        char *args[]={"preview","video","preview.stop",NULL};
        assert(preview_main(3,args)==0);
        assert(sequence==stop_after && !access("preview.captured",F_OK));
        const char *names[]={"first.uyvy","last.uyvy"};
        for(unsigned n=0;n<2;n++) {
            FILE *f=fopen(names[n],"rb");
            assert(f && fread(raw,1,sizeof(raw),f)==sizeof(raw) && fgetc(f)==EOF && !fclose(f));
            for(size_t j=0;j<sizeof(raw);j++) assert(raw[j]==(n?expected:1));
            assert(!unlink(names[n]));
        }
        assert(access("preview.shot",F_OK) && !unlink("preview.captured") && !unlink("preview.stop"));
    }
    assert(!unlink("video") && !unlink("preview.rgb") && !unlink("preview.stream"));
    assert(!chdir("/") && !rmdir(dir));
    return 0;
}
