#define _POSIX_C_SOURCE 200809L
#include "src/platform/linux/linux_display.h"
#include <errno.h>
#include <fcntl.h>
#include <linux/fb.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/ioctl.h>
#include <sys/mman.h>
#include <sys/stat.h>
#include <time.h>
#include <unistd.h>

static void flush(lv_display_t *display, const lv_area_t *area, uint8_t *pixels)
{
    linux_display_t *s=lv_display_get_driver_data(display);
    size_t row_bytes=(size_t)lv_area_get_width(area)*2;
    struct timespec begin,end;
    if(s->measure_flush) clock_gettime(CLOCK_MONOTONIC,&begin);
    if(s->wayland && !s->native_dirty) {
        atomic_fetch_add_explicit(&s->native->revision,1,memory_order_acq_rel);
        s->native_dirty=true;
    }
    for(int y=area->y1;y<=area->y2;++y) {
        unsigned char *target=s->wayland?
            (unsigned char *)(s->native->pixels+(size_t)y*YOUTUBE_UI_WIDTH+area->x1):
            s->mapped+(size_t)y*s->stride+(size_t)area->x1*2;
        memcpy(target,pixels,row_bytes);
        pixels+=row_bytes;
    }
    if(s->native_dirty && lv_display_flush_is_last(display)) {
        atomic_fetch_add_explicit(&s->native->revision,1,memory_order_release);
        s->native_dirty=false;
    }
    if(s->measure_flush) {
        clock_gettime(CLOCK_MONOTONIC,&end);
        s->copied_bytes+=row_bytes*(size_t)lv_area_get_height(area);
        s->copy_ns+=(uint64_t)(end.tv_sec-begin.tv_sec)*1000000000u+end.tv_nsec-begin.tv_nsec;
        if(lv_display_flush_is_last(display)) {
            printf("BROWSER_FB_COPY monotonic_ms=%llu bytes=%llu elapsed_us=%llu\n",
                (unsigned long long)((uint64_t)end.tv_sec*1000u+end.tv_nsec/1000000u),
                (unsigned long long)s->copied_bytes,(unsigned long long)(s->copy_ns/1000u));
            s->copied_bytes=s->copy_ns=0;
        }
    }
    lv_display_flush_ready(display);
}

bool linux_display_open(linux_display_t *s, const char *path)
{
    memset(s,0,sizeof(*s));
    const char *diagnostics=getenv("RADIO_BROWSER_DIAGNOSTICS");
    s->measure_flush=diagnostics && !strcmp(diagnostics,"1");
    s->fd=-1;
    struct fb_fix_screeninfo fixed;
    struct fb_var_screeninfo mode;
    s->fd=open(path,O_RDWR|O_CLOEXEC);
    if(s->fd<0) { perror("framebuffer open"); return false; }
    if(ioctl(s->fd,FBIOGET_FSCREENINFO,&fixed)<0 || ioctl(s->fd,FBIOGET_VSCREENINFO,&mode)<0) {
        perror("framebuffer query"); goto fail;
    }
    if(mode.xres!=1024 || mode.yres!=600 || mode.bits_per_pixel!=16 ||
       mode.xoffset || mode.yoffset || mode.grayscale || mode.nonstd ||
       fixed.type!=FB_TYPE_PACKED_PIXELS || fixed.visual!=FB_VISUAL_TRUECOLOR ||
       mode.red.offset!=11 || mode.red.length!=5 || mode.red.msb_right ||
       mode.green.offset!=5 || mode.green.length!=6 || mode.green.msb_right ||
       mode.blue.offset!=0 || mode.blue.length!=5 || mode.blue.msb_right ||
       mode.transp.length || fixed.line_length<2048 ||
       (uint64_t)fixed.line_length*600>fixed.smem_len) {
        fprintf(stderr,"Unsupported framebuffer: %ux%u bpp=%u stride=%u; mode unchanged\n",
                mode.xres,mode.yres,mode.bits_per_pixel,fixed.line_length);
        goto fail;
    }
    s->stride=fixed.line_length;
    s->bytes=(size_t)s->stride*600;
    void *mapping=mmap(NULL,s->bytes,PROT_READ|PROT_WRITE,MAP_SHARED,s->fd,0);
    if(mapping==MAP_FAILED) { perror("framebuffer mmap"); goto fail; }
    s->mapped=mapping;
    s->saved=malloc(s->bytes);
    s->draw=malloc(1024*40*2);
    if(!s->saved || !s->draw) { fprintf(stderr,"Framebuffer buffer allocation failed\n"); goto fail; }
    memcpy(s->saved,s->mapped,s->bytes);
    s->display=lv_display_create(1024,600);
    if(!s->display) goto fail;
    lv_display_set_driver_data(s->display,s);
    lv_display_set_color_format(s->display,LV_COLOR_FORMAT_RGB565);
    lv_display_set_buffers(s->display,s->draw,NULL,1024*40*2,LV_DISPLAY_RENDER_MODE_PARTIAL);
    lv_display_set_flush_cb(s->display,flush);
    printf("UI_FRAMEBUFFER path=%s mode=1024x600 RGB565 stride=%u\n",path,s->stride);
    return true;
fail:
    linux_display_close(s);
    return false;
}

bool linux_display_prepare_wayland(linux_display_t *s)
{
    int fd=open(YOUTUBE_UI_PATH,O_RDWR|O_CREAT|O_CLOEXEC|O_NOFOLLOW|O_NONBLOCK,0600);
    if(fd<0) return false;
    struct stat identity;
    bool ok=!fstat(fd,&identity) && S_ISREG(identity.st_mode) && identity.st_uid==0 &&
        identity.st_nlink==1 && !(identity.st_mode&0077) && !ftruncate(fd,sizeof(*s->native));
    void *mapping=ok?mmap(NULL,sizeof(*s->native),PROT_READ|PROT_WRITE,MAP_SHARED,fd,0):MAP_FAILED;
    close(fd);
    if(mapping==MAP_FAILED) return false;
    s->native=mapping;
    atomic_init(&s->native->revision,0);
    atomic_init(&s->native->owns_display,0);
    atomic_init(&s->native->video_visible,0);
    atomic_init(&s->native->kms,YOUTUBE_KMS_IDLE);
    return true;
}

bool linux_display_wayland(void *context,bool active,bool video_visible)
{
    linux_display_t *s=context;
    if(!s->native || s->wayland_release_failed) return false;
    atomic_store_explicit(&s->native->video_visible,active && video_visible,memory_order_release);
    if(s->wayland==active) return true;
    unsigned kms=atomic_load_explicit(&s->native->kms,memory_order_acquire);
    if(!active && (kms==YOUTUBE_KMS_ACQUIRED || kms==YOUTUBE_KMS_UNCERTAIN)) {
        s->wayland_release_failed=true;
        fprintf(stderr,"YOUTUBE_DISPLAY release_confirmed=0\n");
        return false;
    }
    if(active) {
        atomic_fetch_add_explicit(&s->native->revision,1,memory_order_acq_rel);
        for(unsigned y=0;y<YOUTUBE_UI_HEIGHT;++y)
            memcpy(s->native->pixels+y*YOUTUBE_UI_WIDTH,s->mapped+y*s->stride,YOUTUBE_UI_WIDTH*2);
        atomic_fetch_add_explicit(&s->native->revision,1,memory_order_release);
    }
    s->wayland=active;
    atomic_store_explicit(&s->native->owns_display,active,memory_order_release);
    lv_obj_invalidate(lv_display_get_screen_active(s->display));
    return true;
}

bool linux_display_close(linux_display_t *s)
{
    unsigned kms=s->native?atomic_load_explicit(&s->native->kms,memory_order_acquire):YOUTUBE_KMS_IDLE;
    bool safe=!s->wayland_release_failed && kms!=YOUTUBE_KMS_ACQUIRED && kms!=YOUTUBE_KMS_UNCERTAIN;
    if(s->display) lv_display_delete(s->display);
    /* Saved data is valid only after both buffers were allocated. */
    if(safe && s->mapped && s->saved && s->draw) memcpy(s->mapped,s->saved,s->bytes);
    else if(s->mapped) safe=false;
    if(s->mapped && munmap(s->mapped,s->bytes)<0) safe=false;
    if(s->native && munmap(s->native,sizeof(*s->native))<0) safe=false;
    if(s->native && unlink(YOUTUBE_UI_PATH) && errno!=ENOENT) safe=false;
    free(s->draw);
    free(s->saved);
    if(s->fd>=0 && close(s->fd)<0) safe=false;
    memset(s,0,sizeof(*s));
    s->fd=-1;
    return safe;
}
