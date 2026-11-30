#define _GNU_SOURCE
#include <fcntl.h>
#include <grp.h>
#include <sched.h>
#include <signal.h>
#include <stdio.h>
#include <string.h>
#include <sys/mount.h>
#include <sys/prctl.h>
#include <sys/stat.h>
#include <unistd.h>
#include <stdlib.h>
#include "local_video_assets.h"

#define PLAYER "/opt/radio4g-browser/opt/player"

/* Exec-only child of the audio worker. All mounts die with the child. */
int local_video_exec(int input,const char *offset,int dvd)
{
    pid_t owner=getppid();
    if(owner<=1) return 1;
    struct stat media;
    if(fstat(input,&media) || (dvd?!S_ISBLK(media.st_mode):!S_ISREG(media.st_mode))) return 1;
    if(unshare(CLONE_NEWNS|CLONE_NEWNET) || mount(NULL,"/",NULL,MS_REC|MS_PRIVATE,NULL) ||
       mount("tmpfs",PLAYER "/dev","tmpfs",MS_NOSUID|MS_NOEXEC,"size=1m,mode=0755") ||
       mount("tmpfs",PLAYER "/run","tmpfs",MS_NOSUID|MS_NODEV,"size=1m,mode=0755") ||
       mount("proc",PLAYER "/proc","proc",MS_NOSUID|MS_NODEV|MS_NOEXEC,NULL) ||
       mkdir(PLAYER "/dev/dri",0755)) return 1;
    const char *basic[]={"null","zero","urandom"};
    for(unsigned i=0;i<3;++i) {
        char src[64],dst[128]; struct stat device;
        snprintf(src,sizeof(src),"/dev/%s",basic[i]); snprintf(dst,sizeof(dst),"%s%s",PLAYER,src);
        if(stat(src,&device) || mknod(dst,S_IFCHR|0666,device.st_rdev) || chmod(dst,0666)) return 1;
    }
    int found=0;
    for(unsigned i=0;i<16 && !found;++i) {
        char path[96],line[32]; struct stat device;
        snprintf(path,sizeof(path),"/sys/class/drm/card%u-LVDS-1/status",i);
        FILE *f=fopen(path,"r"); if(!f) continue;
        found=fgets(line,sizeof(line),f) && !strcmp(line,"connected\n"); fclose(f);
        if(found) {
            snprintf(path,sizeof(path),"/dev/dri/card%u",i);
            if(stat(path,&device) || mknod(PLAYER "/dev/dri/card0",S_IFCHR|0600,device.st_rdev) ||
               chown(PLAYER "/dev/dri/card0",491,490)) return 1;
        }
    }
    if(!found && dvd!=-1) return 1;
    if(dvd && (mknod(PLAYER "/dev/dvd",S_IFBLK|0400,media.st_rdev) ||
               chown(PLAYER "/dev/dvd",491,490))) return 1;
    if(dvd!=-1) {
        if(symlink("/proc/self/fd/196",PLAYER "/run/audio.pcm")) return 1;
        FILE *script=fopen(PLAYER "/run/transport.lua","w");
        if(!script) return 1;
        if(fputs(video_controls,script)==EOF) { fclose(script); return 1; }
        if(fclose(script)) return 1;
    }
    if(dvd!=-1 && (dup2(STDOUT_FILENO,196)<0 || fchown(196,491,490) ||
                   dup2(STDERR_FILENO,STDOUT_FILENO)<0)) return 1;
    if(chroot(PLAYER) || chdir("/") ||
       setgroups(0,NULL) || setgid(490) || setuid(491) ||
       prctl(PR_SET_NO_NEW_PRIVS,1,0,0,0) ||
       prctl(PR_SET_PDEATHSIG,SIGKILL) || getppid()!=owner) return 1;
    if(dvd && (setenv("DVDCSS_CACHE","off",1) ||
               access("/usr/lib/arm-linux-gnueabihf/libdvdcss.so.2",R_OK))) return 200;
    if(dvd==-1) {
        /* libdvdnav indexes titles from one, and durations are in 90 kHz ticks.
         * The exit status carries the longest readable title (1..99). */
        execl("/usr/bin/python3","python3","-I","-B","-c",
              dvd_title_script,"/dev/dvd",(char *)NULL);
        return 200;
    }
    if(setenv("ALSA_CONFIG_PATH","/etc/asound-radio.conf",1)) return 1;
    char start[48],source[64],title[48];
    snprintf(start,sizeof(start),"--start=%.3f",strtoull(offset,NULL,10)/48000.0);
    snprintf(title,sizeof(title),"--demuxer-lavf-o=title=%d",dvd);
    snprintf(source,sizeof(source),"fd://%d",input);
    char *args[32+VIDEO_OUTPUT_COUNT]={"mpv","--no-config","--no-terminal","--no-ytdl","--load-scripts=no",
        "--autoload-files=no","--no-osc",VIDEO_OUTPUT_ARGS,
        "--script=/run/transport.lua","--input-ipc-client=fd://197",
        "--audio-fallback-to-null=no",start};
    unsigned n=0;
    while(args[n]) ++n;
    if(dvd) {
        args[n++]="--demuxer=lavf";
        args[n++]="--demuxer-lavf-format=dvdvideo";
        args[n++]=title;
    }
    args[n++]="--";
    args[n++]=dvd?"/dev/dvd":source;
    execv("/usr/bin/mpv",args);
    return 1;
}
