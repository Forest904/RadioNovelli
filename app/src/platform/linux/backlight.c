#define _POSIX_C_SOURCE 200809L
#include "src/platform/linux/backlight.h"
#include <fcntl.h>
#include <glob.h>
#include <stdio.h>
#include <string.h>
#include <unistd.h>
static bool read_level(const char *path,unsigned *value)
{
    FILE *f=fopen(path,"r");
    if(!f) return false;
    char extra;
    bool ok=fscanf(f,"%u %c",value,&extra)==1;
    fclose(f); return ok;
}
bool backlight_open(backlight_t *b,const char *pattern)
{
    memset(b,0,sizeof(*b));
    glob_t paths={0};
    int rc=glob(pattern,0,NULL,&paths);
    bool ok=!rc && paths.gl_pathc==1 && strlen(paths.gl_pathv[0])<sizeof(b->path);
    if(ok) strcpy(b->path,paths.gl_pathv[0]);
    globfree(&paths);
    if(!ok) return false;
    char path[280]; const char *slash=strrchr(b->path,'/');
    if(!slash || strcmp(slash+1,"brightness")) return false;
    snprintf(path,sizeof(path),"%.*s/max_brightness",(int)(slash-b->path),b->path);
    return read_level(path,&b->maximum) && b->maximum>0 && b->maximum<=100000;
}
bool backlight_set(backlight_t *b,unsigned percent)
{
    b->valid=false;
    if(percent>100 || !b->maximum || b->maximum>100000) return false;
    b->requested=percent*b->maximum/100;
    char value[24]; int n=snprintf(value,sizeof(value),"%u\n",b->requested);
    int fd=open(b->path,O_WRONLY|O_CLOEXEC);
    if(fd<0) return false;
    bool ok=write(fd,value,(size_t)n)==n;
    if(close(fd)) ok=false;
    b->valid=ok && read_level(b->path,&b->observed) && b->observed==b->requested;
    return b->valid;
}
