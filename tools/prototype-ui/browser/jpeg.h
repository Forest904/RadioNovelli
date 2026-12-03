#ifndef RADIO_BROWSER_JPEG_H
#define RADIO_BROWSER_JPEG_H
#include <stddef.h>
#include <stdbool.h>
/* Bounded baseline JPEG header validation before handing untrusted dimensions
 * to LVGL. Progressive/other SOF modes are deliberately not accepted. */
static inline bool browser_jpeg_size(const unsigned char *p,size_t n,unsigned *width,unsigned *height)
{
    if(n<4 || p[0]!=255 || p[1]!=216) return 0;
    size_t at=2;
    while(at<n) {
        if(p[at++]!=255) return 0;
        while(at<n && p[at]==255) ++at;
        if(at>=n) return 0;
        unsigned marker=p[at++];
        if(marker==217 || marker==218 || marker==0 || marker==216) return 0;
        if(at+2>n) return 0;
        size_t length=(size_t)p[at]*256+p[at+1];
        if(length<2 || length>n-at) return 0;
        if(marker==192) {
            if(length!=17 || p[at+2]!=8 || p[at+7]!=3) return false;
            *width=(unsigned)p[at+5]*256+p[at+6];
            *height=(unsigned)p[at+3]*256+p[at+4];
            return true;
        }
        at+=length;
    }
    return 0;
}
static inline unsigned browser_jpeg_height(const unsigned char *p,size_t n)
{
    unsigned width,height;
    return browser_jpeg_size(p,n,&width,&height) && width==1024 &&
        (height==480 || height==216)?height:0;
}
#endif
