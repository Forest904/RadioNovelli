#define _POSIX_C_SOURCE 200809L
#include "src/platform/linux/linux_display.h"
#include <fcntl.h>
#include <linux/fb.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/ioctl.h>
#include <sys/mman.h>
#include <time.h>
#include <unistd.h>

static void flush(lv_display_t *display, const lv_area_t *area, uint8_t *pixels)
{
    linux_display_t *s=lv_display_get_driver_data(display);
    size_t row_bytes=(size_t)lv_area_get_width(area)*2;
    struct timespec begin,end;
    if(s->measure_flush) clock_gettime(CLOCK_MONOTONIC,&begin);
    for(int y=area->y1;y<=area->y2;++y) {
        memcpy(s->mapped+(size_t)y*s->stride+(size_t)area->x1*2,pixels,row_bytes);
        pixels+=row_bytes;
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

bool linux_display_close(linux_display_t *s)
{
    bool safe=true;
    if(s->display) lv_display_delete(s->display);
    /* Saved data is valid only after both buffers were allocated. */
    if(s->mapped && s->saved && s->draw) memcpy(s->mapped,s->saved,s->bytes);
    else if(s->mapped) safe=false;
    if(s->mapped && munmap(s->mapped,s->bytes)<0) safe=false;
    free(s->draw);
    free(s->saved);
    if(s->fd>=0 && close(s->fd)<0) safe=false;
    memset(s,0,sizeof(*s));
    s->fd=-1;
    return safe;
}
