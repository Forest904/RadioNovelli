#define _GNU_SOURCE
#include <fcntl.h>
#include <errno.h>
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
#include "local_video.h"

#define PLAYER "/opt/radio4g-browser/opt/player"

static int fail(const char *phase,int dvd,int status,int error)
{
    fprintf(stderr,"LOCAL_VIDEO_FAIL phase=%s dvd=%d status=%d errno=%d\n",
            phase,dvd,status,error);
    return status;
}

/* Exec-only child of the audio worker. All mounts die with the child. */
int local_video_exec(int input,const char *offset,int dvd)
{
    pid_t owner=getppid();
    if(owner<=1) return LOCAL_VIDEO_SETUP_FAILED;
    struct stat media;
    if(fstat(input,&media)) return fail("input",dvd,LOCAL_VIDEO_SETUP_FAILED,errno);
    if(dvd?!S_ISBLK(media.st_mode):!S_ISREG(media.st_mode))
        return fail("input",dvd,LOCAL_VIDEO_SETUP_FAILED,EINVAL);
    const char *executable=dvd==-1?"/usr/bin/python3":"/usr/bin/mpv";
    if((dvd==-1?access(PLAYER "/usr/bin/python3",X_OK):access(PLAYER "/usr/bin/mpv",X_OK)) ||
       (dvd!=-1 && access(PLAYER "/etc/asound-radio.conf",R_OK)) ||
       (dvd && (access(PLAYER "/usr/lib/arm-linux-gnueabihf/libdvdcss.so.2",R_OK) ||
                access(PLAYER "/usr/lib/arm-linux-gnueabihf/libdvdnav.so.4",R_OK))))
        return fail("runtime",dvd,LOCAL_VIDEO_RUNTIME_MISSING,errno);
    if(unshare(CLONE_NEWNS|CLONE_NEWNET) || mount(NULL,"/",NULL,MS_REC|MS_PRIVATE,NULL) ||
       mount("tmpfs",PLAYER "/dev","tmpfs",MS_NOSUID|MS_NOEXEC,"size=1m,mode=0755") ||
       mount("tmpfs",PLAYER "/run","tmpfs",MS_NOSUID|MS_NODEV,"size=1m,mode=0755") ||
       mount("proc",PLAYER "/proc","proc",MS_NOSUID|MS_NODEV|MS_NOEXEC,NULL) ||
       mkdir(PLAYER "/dev/dri",0755)) return fail("sandbox_mount",dvd,LOCAL_VIDEO_SETUP_FAILED,errno);
    const char *basic[]={"null","zero","urandom"};
    for(unsigned i=0;i<3;++i) {
        char src[64],dst[128]; struct stat device;
        snprintf(src,sizeof(src),"/dev/%s",basic[i]); snprintf(dst,sizeof(dst),"%s%s",PLAYER,src);
        if(stat(src,&device) || mknod(dst,S_IFCHR|0666,device.st_rdev) || chmod(dst,0666))
            return fail("sandbox_device",dvd,LOCAL_VIDEO_SETUP_FAILED,errno);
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
               chown(PLAYER "/dev/dri/card0",491,490)) return fail("display_device",dvd,LOCAL_VIDEO_SETUP_FAILED,errno);
        }
    }
    if(!found && dvd!=-1) return fail("display_device",dvd,LOCAL_VIDEO_SETUP_FAILED,ENODEV);
    if(dvd && (mknod(PLAYER "/dev/dvd",S_IFBLK|0400,media.st_rdev) ||
               chown(PLAYER "/dev/dvd",491,490))) return fail("dvd_device",dvd,LOCAL_VIDEO_SETUP_FAILED,errno);
    if(dvd!=-1) {
        if(symlink("/proc/self/fd/196",PLAYER "/run/audio.pcm"))
            return fail("audio_pipe",dvd,LOCAL_VIDEO_SETUP_FAILED,errno);
        FILE *script=fopen(PLAYER "/run/transport.lua","w");
        if(!script) return fail("controls",dvd,LOCAL_VIDEO_SETUP_FAILED,errno);
        if(fputs(video_controls,script)==EOF) {
            int error=errno;
            fclose(script);
            return fail("controls",dvd,LOCAL_VIDEO_SETUP_FAILED,error);
        }
        if(fclose(script)) return fail("controls",dvd,LOCAL_VIDEO_SETUP_FAILED,errno);
    }
    if(dvd!=-1 && (dup2(STDOUT_FILENO,196)<0 || fchown(196,491,490) ||
                   dup2(STDERR_FILENO,STDOUT_FILENO)<0))
        return fail("audio_pipe",dvd,LOCAL_VIDEO_SETUP_FAILED,errno);
    if(chroot(PLAYER) || chdir("/") ||
       setgroups(0,NULL) || setgid(490) || setuid(491) ||
       prctl(PR_SET_NO_NEW_PRIVS,1,0,0,0) ||
       prctl(PR_SET_PDEATHSIG,SIGKILL))
        return fail("sandbox_identity",dvd,LOCAL_VIDEO_SETUP_FAILED,errno);
    if(getppid()!=owner) return LOCAL_VIDEO_SETUP_FAILED;
    if(dvd && setenv("DVDCSS_CACHE","off",1))
        return fail("environment",dvd,LOCAL_VIDEO_SETUP_FAILED,errno);
    if(dvd==-1) {
        /* libdvdnav indexes titles from one, and durations are in 90 kHz ticks.
         * The exit status carries the longest readable title (1..99). */
        execl(executable,"python3","-I","-B","-c",
              dvd_title_script,"/dev/dvd",(char *)NULL);
        return fail("exec",dvd,LOCAL_VIDEO_RUNTIME_MISSING,errno);
    }
    if(setenv("ALSA_CONFIG_PATH","/etc/asound-radio.conf",1))
        return fail("environment",dvd,LOCAL_VIDEO_SETUP_FAILED,errno);
    char start[48],source[64],title[48];
    snprintf(start,sizeof(start),"--start=%.3f",strtoull(offset,NULL,10)/48000.0);
    snprintf(title,sizeof(title),"--demuxer-lavf-o=title=%d",dvd);
    snprintf(source,sizeof(source),"fd://%d",input);
    char *args[32+VIDEO_OUTPUT_COUNT]={"mpv","--no-config","--quiet","--msg-level=all=no,transport=info",
        "--no-ytdl","--load-scripts=no",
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
    execv(executable,args);
    return fail("exec",dvd,LOCAL_VIDEO_RUNTIME_MISSING,errno);
}
