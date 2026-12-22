#define _POSIX_C_SOURCE 200809L
#include "src/platform/linux/backlight.h"
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>
static void put(const char *path,const char *value)
{ FILE *f=fopen(path,"w"); assert(f); assert(fputs(value,f)>=0); assert(!fclose(f)); }
int main(void)
{
    char dir[]="/tmp/radio4g-backlight-XXXXXX"; assert(mkdtemp(dir));
    char path[256],max[256]; snprintf(path,sizeof(path),"%s/brightness",dir);
    snprintf(max,sizeof(max),"%s/max_brightness",dir);
    backlight_t b; assert(!backlight_open(&b,path));
    put(path,"0\n"); put(max,"0\n"); assert(!backlight_open(&b,path));
    put(max,"100001\n"); assert(!backlight_open(&b,path));
    put(max,"10\n"); assert(backlight_open(&b,path));
    assert(backlight_set(&b,50) && b.observed==5 && b.valid);
    assert(!backlight_set(&b,101) && !b.valid);
    assert(backlight_set(&b,0) && b.observed==0);
    assert(!unlink(path)); assert(!backlight_set(&b,50) && !b.valid);
    assert(!unlink(max)); assert(!rmdir(dir)); return 0;
}
