#define _POSIX_C_SOURCE 200809L
#include "components/browser/client.h"
#include "components/browser/frame_decode.h"
#include "components/browser/jpeg.h"
#include <stdio.h>
#include <stdlib.h>
#include <time.h>

int main(int argc,char **argv)
{
    if(argc!=2) return 2;
    FILE *file=fopen(argv[1],"rb");
    if(!file) return 2;
    unsigned char *data=malloc(BROWSER_FRAME_MAX+1u);
    if(!data) { fclose(file); return 2; }
    size_t size=fread(data,1,BROWSER_FRAME_MAX+1u,file);
    bool readable=!ferror(file);
    fclose(file);
    unsigned width,height;
    if(!readable || size>BROWSER_FRAME_MAX || !browser_jpeg_size(data,size,&width,&height) ||
       !width || width>1024 || !height || height>480) { free(data); return 2; }
    size_t count=(size_t)width*height;
    uint16_t *pixels=malloc(count*sizeof(*pixels));
    if(!pixels) { free(data); return 2; }
    struct timespec begin,end;
    clock_gettime(CLOCK_MONOTONIC,&begin);
    unsigned iterations=32;
    for(unsigned i=0;i<iterations;++i) {
        if(!browser_decode_rgb565(data,size,width,height,pixels)) {
            free(pixels);
            free(data);
            return 1;
        }
    }
    clock_gettime(CLOCK_MONOTONIC,&end);
    uint32_t checksum=0;
    for(size_t i=0;i<count;++i) checksum=31u*checksum+pixels[i];
    printf("YOUTUBE_JPEG width=%u height=%u runs=%u average_ms=%.3f checksum=%08x\n",
           width,height,iterations,
           ((end.tv_sec-begin.tv_sec)*1000.0+(end.tv_nsec-begin.tv_nsec)/1000000.0)/iterations,
           (unsigned)checksum);
    free(pixels);
    free(data);
    return 0;
}
