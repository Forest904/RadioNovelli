#define _POSIX_C_SOURCE 200809L
#include "components/camera/camera.h"
#include <time.h>
#include <stdlib.h>
const char *cam_socket_path(void)
{
#ifdef CAMERA_TESTING
    if(getenv("CAM_TEST_SOCKET")) return getenv("CAM_TEST_SOCKET");
#endif
    return CAM_SOCKET;
}
const char *cam_state_path(void)
{
#ifdef CAMERA_TESTING
    if(getenv("CAM_TEST_STATE")) return getenv("CAM_TEST_STATE");
#endif
    return "/run/radio4g-camera-state";
}
static int clip(int x) { return x<0?0:x>255?255:x; }
static uint16_t pixel565(int y,int u,int v)
{
    int r=clip((298*y+409*v+128)>>8),g=clip((298*y-100*u-208*v+128)>>8),b=clip((298*y+516*u+128)>>8);
    return (uint16_t)(((r>>3)<<11)|((g>>2)<<5)|(b>>3));
}
void cam_preview_convert(const uint8_t *raw,uint16_t *small)
{
    for(unsigned y=0;y<CAM_PREVIEW_H;y++) {
        const uint8_t *pair=raw+y*2*CAM_WIDTH*2;
        for(unsigned x=0;x<CAM_PREVIEW_W;x++,pair+=4)
            *small++=pixel565(pair[1]-16,pair[0]-128,pair[2]-128);
    }
}
/* BT.601 limited range, integer coefficients; RGB565 native little endian on ARM. */
bool cam_convert(const uint8_t *raw,size_t bytes,uint16_t *rgb,unsigned w,unsigned h)
{
    if(!raw || !rgb || !w || !h || w%2 || w>CAM_WIDTH || h>CAM_HEIGHT || bytes!=(size_t)w*h*2) return false;
    for(size_t p=0;p<bytes;p+=4) {
        int u=(int)raw[p]-128,v=(int)raw[p+2]-128;
        for(unsigned n=0;n<2;n++) {
            int y=(int)raw[p+1+n*2]-16;
            rgb[p/2+n]=pixel565(y,u,v);
        }
    }
    return true;
}
void cam_raw_thumbnail(const uint8_t *raw,uint16_t *thumb)
{
    for(unsigned y=0;y<CAM_THUMB_H;y++) {
        const uint8_t *pair=raw+((y*4+2)*CAM_WIDTH+2)*2;
        for(unsigned x=0;x<CAM_THUMB_W;x++,pair+=8)
            *thumb++=pixel565(pair[1]-16,pair[0]-128,pair[2]-128);
    }
}
void cam_thumbnail(const uint16_t *rgb,uint16_t *thumb)
{
    for(unsigned y=0;y<CAM_THUMB_H;y++) for(unsigned x=0;x<CAM_THUMB_W;x++)
        thumb[y*CAM_THUMB_W+x]=rgb[(y*4+2)*CAM_WIDTH+x*4+2];
}
uint64_t cam_now(void)
{ struct timespec t; clock_gettime(CLOCK_MONOTONIC,&t); return (uint64_t)t.tv_sec*1000+t.tv_nsec/1000000; }
