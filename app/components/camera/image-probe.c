#include "components/camera/camera.h"
#include <stdio.h>
#include <stdlib.h>
int main(int argc,char **argv)
{
    if(argc!=3) return 2;
    FILE *in=fopen(argv[1],"rb"); if(!in) return 1;
    unsigned char *raw=malloc(CAM_BYTES); uint16_t *pixels=malloc(CAM_BYTES);
    bool ok=raw && pixels && fread(raw,1,CAM_BYTES,in)==CAM_BYTES && fgetc(in)==EOF;
    fclose(in);
    ok=ok && cam_convert(raw,CAM_BYTES,pixels,CAM_WIDTH,CAM_HEIGHT);
    FILE *out=ok?fopen(argv[2],"wb"):NULL;
    if(out) { ok=fwrite(pixels,1,CAM_BYTES,out)==CAM_BYTES; if(fclose(out)) ok=false; } else ok=false;
    free(raw); free(pixels); return ok?0:1;
}
