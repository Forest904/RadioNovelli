/* Privileged outer supervisor; Chromium itself always runs as uid/gid 490.
 * Built into the initramfs, never setuid. No command-line supplied paths.
 * A separate PID namespace kills even setsid descendants if its init dies.
 */
#define _GNU_SOURCE
#include <errno.h>
#include <fcntl.h>
#include <grp.h>
#include <sched.h>
#include <signal.h>
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/file.h>
#include <sys/mount.h>
#include <sys/prctl.h>
#include <sys/resource.h>
#include <sys/socket.h>
#include <sys/stat.h>
#include <sys/types.h>
#include <sys/statvfs.h>
#include <sys/wait.h>
#include <unistd.h>
#ifndef ROOT
#define ROOT "/opt/radio4g-browser"
#endif
#define PLAYER_ROOT ROOT "/opt/player"
#ifndef BRIDGE_ROOT
#define BRIDGE_ROOT "/usr/share/radio4g-browser"
#endif
#ifdef BROWSER_TESTING
#include <time.h>
static bool probe_gpu;

/* Test build only. Numeric kernel counters, never cmdline, page data or stderr
 * from Chromium. Sample in the owning mount namespace before cgroup removal. */
static void diagnostics(pid_t child, int final)
{
    struct timespec now;
    clock_gettime(CLOCK_MONOTONIC,&now);
    fprintf(stderr,"BROWSER_RESOURCE time_ms=%lld final=%d\n",
            (long long)now.tv_sec*1000+now.tv_nsec/1000000,final);
    const char *names[]={"memory.current","memory.peak","memory.events","memory.pressure","memory.stat",
                         "pids.current","pids.events","cpu.stat","cgroup.procs"};
    for(unsigned i=0;i<sizeof(names)/sizeof(names[0]);i++) {
        char path[512],buf[2048];
        snprintf(path,sizeof(path),ROOT "/run/cgroup/radio4g-browser/%s",names[i]);
        int fd=open(path,O_RDONLY|O_CLOEXEC);
        ssize_t n=fd<0?-1:read(fd,buf,sizeof(buf)-1);
        if(fd>=0) close(fd);
        if(n<0) { fprintf(stderr,"BROWSER_RESOURCE %s unavailable\n",names[i]); continue; }
        buf[n]=0;
        fprintf(stderr,"BROWSER_RESOURCE %s %s\n",names[i],buf);
        if(!strcmp(names[i],"cgroup.procs")) {
            char *save=NULL;
            for(char *pid=strtok_r(buf,"\n",&save);pid;pid=strtok_r(NULL,"\n",&save)) {
                long value=strtol(pid,NULL,10);
                if(value<=0) continue;
                char statpath[64],statbuf[4096];
                snprintf(statpath,sizeof(statpath),"/proc/%ld/stat",value);
                FILE *f=fopen(statpath,"r");
                if(!f) continue;
                char *line=fgets(statbuf,sizeof(statbuf),f); fclose(f);
                char *tail=line?strrchr(statbuf,')'):NULL;
                if(!tail) continue;
                char *fields=NULL; unsigned field=3;
                fprintf(stderr,"BROWSER_PROCESS pid=%ld",value);
                for(char *v=strtok_r(tail+2," \n",&fields);v;v=strtok_r(NULL," \n",&fields),field++) {
                    if(field==4 || field==14 || field==15 || field==20 || field==22 || field==52)
                        fprintf(stderr," f%u=%llu",field,strtoull(v,NULL,10));
                }
                fputc('\n',stderr);
                snprintf(statpath,sizeof(statpath),"/proc/%ld/status",value);
                f=fopen(statpath,"r");
                if(f) {
                    while(fgets(statbuf,sizeof(statbuf),f)) {
                        if(!strncmp(statbuf,"NSpid:",6) || !strncmp(statbuf,"Uid:",4) ||
                           !strncmp(statbuf,"Seccomp:",8) || !strncmp(statbuf,"NoNewPrivs:",11))
                            fprintf(stderr,"BROWSER_PROCESS_SECURITY pid=%ld %s",value,statbuf);
                    }
                    fclose(f);
                }
            }
        }
    }
    FILE *mem=fopen("/proc/meminfo","r");
    if(mem) {
        char line[256];
        while(fgets(line,sizeof(line),mem))
            if(!strncmp(line,"MemAvailable:",13)) fprintf(stderr,"BROWSER_HOST %s",line);
        fclose(mem);
    }
    const char *mounts[]={"dev/shm","run"};
    for(unsigned i=0;i<2;i++) {
        char path[128]; struct statvfs fs;
        snprintf(path,sizeof(path),"/proc/%ld/root/%s",(long)child,mounts[i]);
        if(statvfs(path,&fs)==0)
            fprintf(stderr,"BROWSER_TMPFS index=%u bytes=%llu available=%llu\n",i,
                (unsigned long long)fs.f_blocks*fs.f_frsize,
                (unsigned long long)fs.f_bavail*fs.f_frsize);
    }
    fflush(stderr);
}
#endif

#define UID 490
static volatile sig_atomic_t interrupted;
static void stop(int signum) { (void)signum; interrupted=1; }
static void fail(void) { _exit(125); }
static void require(int result) { if(result<0) fail(); }
static void write_value(const char *path,const char *value)
{
    int fd=open(path,O_WRONLY|O_CLOEXEC|O_NOFOLLOW);
    require(fd);
    size_t length=strlen(value);
    if(write(fd,value,length)!=(ssize_t)length) fail();
    require(close(fd));
}
static void limit(int resource,rlim_t size)
{
    struct rlimit value={size,size}; require(setrlimit(resource,&value));
}
static void bind_readonly(const char *source,const char *target)
{
    require(mount(source,target,NULL,MS_BIND,NULL));
    require(mount(NULL,target,NULL,MS_REMOUNT|MS_BIND|MS_RDONLY|MS_NOSUID|MS_NODEV,NULL));
}
static void player_device(const char *host,const char *path)
{
    struct stat st;
    require(lstat(host,&st));
    if(!S_ISCHR(st.st_mode)) fail();
    require(mknod(path,S_IFCHR|0600,st.st_rdev));
    require(chown(path,491,UID));
}

/* This sibling sees the display and decoder. The Chromium namespace keeps
 * its original four character devices. Both are reaped by the namespace init. */
static void player_broker(int fd)
{
    close(STDIN_FILENO); close(STDOUT_FILENO);
    require(unshare(CLONE_NEWNS));
    require(mount(NULL,"/",NULL,MS_REC|MS_PRIVATE,NULL));
    require(mount("tmpfs",PLAYER_ROOT "/dev","tmpfs",MS_NOSUID|MS_NOEXEC,"size=1m,mode=0755"));
    const char *basic[]={"null","zero","random","urandom"};
    for(size_t i=0;i<sizeof(basic)/sizeof(*basic);i++) {
        char src[32],dst[sizeof(PLAYER_ROOT)+32];
        snprintf(src,sizeof(src),"/dev/%s",basic[i]);
        snprintf(dst,sizeof(dst),PLAYER_ROOT "/dev/%s",basic[i]);
        player_device(src,dst);
    }
    require(mkdir(PLAYER_ROOT "/dev/dri",0755));
    for(int i=0;i<16;i++) {
        char status[96],source[40],state[32];
        snprintf(status,sizeof(status),"/sys/class/drm/card%d-LVDS-1/status",i);
        FILE *f=fopen(status,"r");
        if(!f) continue;
        bool connected=fgets(state,sizeof(state),f) && !strcmp(state,"connected\n");
        fclose(f);
        if(connected) {
            snprintf(source,sizeof(source),"/dev/dri/card%d",i);
            player_device(source,PLAYER_ROOT "/dev/dri/card0");
            break;
        }
    }
    for(int i=0;i<64;i++) {
        char path[80],name[80],source[32],target[sizeof(PLAYER_ROOT)+32];
        snprintf(path,sizeof(path),"/sys/class/video4linux/video%d/name",i);
        FILE *f=fopen(path,"r");
        if(!f) continue;
        bool decoder=fgets(name,sizeof(name),f) && !strcmp(name,"coda-video-decoder\n");
        fclose(f);
        if(!decoder) continue;
        snprintf(source,sizeof(source),"/dev/video%d",i);
        snprintf(target,sizeof(target),PLAYER_ROOT "/dev/video%d",i);
        player_device(source,target);
    }
    require(mount("tmpfs",PLAYER_ROOT "/run","tmpfs",MS_NOSUID|MS_NODEV,"size=32m,mode=0755"));
    require(mount(ROOT "/proc",PLAYER_ROOT "/proc",NULL,MS_BIND,NULL));
    bind_readonly(ROOT "/etc/resolv.conf",PLAYER_ROOT "/etc/resolv.conf");
    if(access(ROOT "/run/audio.pcm",F_OK)==0) {
        int pcm=open(PLAYER_ROOT "/run/audio.pcm",O_CREAT|O_EXCL|O_WRONLY|O_CLOEXEC,0600);
        require(pcm); close(pcm);
        require(mount(ROOT "/run/audio.pcm",PLAYER_ROOT "/run/audio.pcm",NULL,MS_BIND,NULL));
    }
    require(mkdir(PLAYER_ROOT "/run/player",0700)); require(chown(PLAYER_ROOT "/run/player",491,UID));
    require(chroot(PLAYER_ROOT)); require(chdir("/"));
    require(setgroups(0,NULL)); require(setgid(UID)); require(setuid(491));
    require(prctl(PR_SET_NO_NEW_PRIVS,1,0,0,0));
    clearenv();
    require(setenv("PATH","/usr/bin:/bin",1));
    require(setenv("HOME","/run/player",1));
    require(setenv("TMPDIR","/run/player",1));
    require(setenv("ALSA_CONFIG_PATH","/etc/asound-radio.conf",1));
    require(setenv("PYTHONDONTWRITEBYTECODE","1",1));
    char number[24]; snprintf(number,sizeof(number),"%d",fd);
    require(fcntl(fd,F_SETFD,0));
    execl("/usr/bin/python3","python3","/opt/bridge/video_player.py",number,(char *)NULL);
    fail();
}
static void init_process(void)
{
    /* Parent supervisor death, including SIGKILL/OOM, destroys this namespace. */
    pid_t parent=getppid();
    require(prctl(PR_SET_PDEATHSIG,SIGKILL));
    if(getppid()!=parent || parent==1) fail();
    require(mount("proc",ROOT "/proc","proc",MS_NOSUID|MS_NODEV|MS_NOEXEC,NULL));
    int player_fd=-1;
    if(access(ROOT "/opt/bridge/video_player.py",R_OK)==0 && access(PLAYER_ROOT "/usr/bin/mpv",X_OK)==0) {
        int pair[2]; require(socketpair(AF_UNIX,SOCK_SEQPACKET|SOCK_CLOEXEC,0,pair));
        pid_t broker=fork(); require(broker);
        if(!broker) { close(pair[0]); player_broker(pair[1]); fail(); }
        close(pair[1]); player_fd=pair[0];
    }
    /* Overmount the namespace root before chroot: a plain chroot is rejected
     * by create_user_ns(current_chrooted), including Chromium's sandbox.
     * Unlike pivot_root this also works with an initramfs rootfs. The mount
     * namespace is private; the outer supervisor and application keep theirs.
     */
    require(unshare(CLONE_NEWNS));
    require(chdir(ROOT));
    require(mount(".","/",NULL,MS_MOVE,NULL));
    require(chroot(".")); require(chdir("/"));
    pid_t worker=fork(); require(worker);
    if(!worker) {
        require(setgroups(0,NULL)); require(setgid(UID)); require(setuid(UID));
        require(prctl(PR_SET_NO_NEW_PRIVS,1,0,0,0));
        require(setpriority(PRIO_PROCESS,0,10));
        limit(RLIMIT_CORE,0); limit(RLIMIT_NOFILE,1024);
        umask(077);
#ifdef BROWSER_TESTING
        const char *mode=getenv("RADIO_BROWSER_PROBE_MODE");
        bool pipe_probe=mode && !strcmp(mode,"pipe");
#endif
        bool baseline_frames=false;
#ifdef BROWSER_TESTING
        const char *profile=getenv("RADIO_BROWSER_FRAME_PROFILE");
        baseline_frames=profile && !strcmp(profile,"baseline");
#endif
        clearenv();
        if(player_fd>=0) {
            char number[24]; snprintf(number,sizeof(number),"%d",player_fd);
            require(fcntl(player_fd,F_SETFD,0));
            require(setenv("RADIO_BROWSER_PLAYER_FD",number,1));
        }
        if(baseline_frames) require(setenv("RADIO_BROWSER_FRAME_PROFILE","baseline",1));
        require(setenv("PATH","/usr/bin:/bin",1));
        require(setenv("HOME","/run/browser",1));
        require(setenv("TMPDIR","/run/tmp",1));
        require(setenv("LANG","C.UTF-8",1));
        require(setenv("PYTHONDONTWRITEBYTECODE","1",1));
        if(access("/run/audio.pcm",F_OK)==0) {
            require(setenv("ALSA_CONFIG_PATH","/run/asound.conf",1));
            require(setenv("RADIO_BROWSER_AUDIO","1",1));
        }
#ifdef BROWSER_TESTING
        require(setenv("RADIO_BROWSER_TEST_DIAGNOSTICS","1",1));
        if(probe_gpu) require(setenv("RADIO_BROWSER_GPU_PROBE","1",1));
        if(pipe_probe) require(setenv("RADIO_BROWSER_PROBE_MODE","pipe",1));
#endif
        execl("/usr/bin/python3","python3","/opt/bridge/bridge.py",
              "--executable","/opt/chromium/chrome","--runtime","/run/browser",(char *)NULL);
        fail();
    }
    if(player_fd>=0) close(player_fd);
    close(0); close(1);
#ifndef BROWSER_TESTING
    close(2);
#endif
    int status=0;
    for(;;) {
        pid_t child=waitpid(-1,&status,0);
#ifdef BROWSER_TESTING
        if(child>0) {
            fprintf(stderr,"BROWSER_REAP namespace_pid=%ld worker=%d status=%d\n",
                    (long)child,child==worker,status);
            fflush(stderr);
        }
#endif
        if(child==worker) _exit(WIFEXITED(status)?WEXITSTATUS(status):126);
        if(child<0 && errno!=EINTR) fail();
    }
}
int main(int argc,char **argv)
{
    if(geteuid()!=0) return 125;
    int lock=open("/run/radio4g-browser.lock",O_CREAT|O_RDWR|O_CLOEXEC|O_NOFOLLOW,0600);
    require(lock); require(flock(lock,LOCK_EX|LOCK_NB));
    if(argc==2 && !strcmp(argv[1],"--idle")) return 0;
    if(argc!=1) return 125;
    pid_t parent=getppid();
    require(prctl(PR_SET_PDEATHSIG,SIGKILL));
    if(getppid()!=parent || parent==1) return 125;
    require(unshare(CLONE_NEWNS));
    require(mount(NULL,"/",NULL,MS_REC|MS_PRIVATE,NULL));
    /* ROOT must already be the verified read-only squashfs, mounted by boot. */
    struct stat st;
    require(stat(ROOT "/opt/chromium/chrome",&st));
    if(st.st_uid!=0 || (st.st_mode&022)) return 125;
    struct statvfs filesystem; require(statvfs(ROOT,&filesystem));
    if(!(filesystem.f_flag&ST_RDONLY)) return 125;
    /* Small, versioned controls belong to the initramfs. Keep the large,
     * hash-verified engine/runtime unchanged across bridge-only fixes. */
    const char *controls[]={"bridge.py","cdp.py","url.py"};
    for(unsigned i=0;i<3;i++) {
        char source[sizeof(BRIDGE_ROOT)+32],target[sizeof(ROOT)+40];
        snprintf(source,sizeof(source),BRIDGE_ROOT "/%s",controls[i]);
        snprintf(target,sizeof(target),ROOT "/opt/bridge/%s",controls[i]);
        require(lstat(source,&st));
        if(!S_ISREG(st.st_mode) || st.st_uid!=0 || (st.st_mode&022)) return 125;
        bind_readonly(source,target);
    }
    require(mount("tmpfs",ROOT "/run","tmpfs",MS_NOSUID|MS_NODEV,"size=268435456,mode=0755"));
    int empty_resolver=open(ROOT "/run/resolv.conf",O_WRONLY|O_CREAT|O_EXCL|O_CLOEXEC,0444);
    require(empty_resolver); require(close(empty_resolver));
    int resolver_available=access("/etc/resolv.conf",R_OK)==0;
#ifdef BROWSER_TESTING
    if(getenv("RADIO_BROWSER_TEST_EMPTY_RESOLVER")) resolver_available=0;
#endif
    bind_readonly(resolver_available?"/etc/resolv.conf":ROOT "/run/resolv.conf",ROOT "/etc/resolv.conf");
    require(mkdir(ROOT "/run/browser",0700)); require(chown(ROOT "/run/browser",UID,UID));
    require(mkdir(ROOT "/run/tmp",0700)); require(chown(ROOT "/run/tmp",UID,UID));
    struct stat pcm;
    if(lstat("/run/radio4g-browser-pcm/pcm",&pcm)==0) {
        if(!S_ISFIFO(pcm.st_mode) || pcm.st_uid!=0 || pcm.st_gid!=UID ||
           (pcm.st_mode&0777)!=0620) { errno=EPERM; fail(); }
        int placeholder=open(ROOT "/run/audio.pcm",O_CREAT|O_EXCL|O_WRONLY|O_CLOEXEC,0600);
        require(placeholder); close(placeholder);
        require(mount("/run/radio4g-browser-pcm/pcm",ROOT "/run/audio.pcm",NULL,MS_BIND,NULL));
        placeholder=open(ROOT "/run/asound.conf",O_CREAT|O_EXCL|O_WRONLY|O_CLOEXEC,0444);
        require(placeholder); close(placeholder);
        bind_readonly(BRIDGE_ROOT "/asound.conf",ROOT "/run/asound.conf");
    } else if(errno!=ENOENT) fail();
#ifdef BROWSER_TESTING
    const char *gpu_option=getenv("RADIO_BROWSER_GPU_PROBE");
    if(gpu_option && !strcmp(gpu_option,"1")) {
        char driver[256];
        ssize_t len=readlink("/sys/class/drm/renderD128/device/driver",driver,sizeof(driver)-1);
        if(len>0 && len<(ssize_t)sizeof(driver)-1) {
            driver[len]='\0';
            const char *name=strrchr(driver,'/');
            probe_gpu=name && !strcmp(name,"/etnaviv");
        }
    }
    if(probe_gpu) {
        require(mount("tmpfs",ROOT "/dev","tmpfs",MS_NOSUID|MS_NOEXEC,"size=1m,mode=0755"));
        require(mkdir(ROOT "/dev/shm",0755));
        require(mkdir(ROOT "/dev/dri",0755));
        player_device("/dev/dri/renderD128",ROOT "/dev/dri/renderD128");
        require(chown(ROOT "/dev/dri/renderD128",UID,UID));
    }
#endif
    require(mount("tmpfs",ROOT "/dev/shm","tmpfs",MS_NOSUID|MS_NODEV|MS_NOEXEC,"size=67108864,mode=1777"));
    /* Only these character devices exist in the browser image. */
    const char *devices[]={"null","zero","random","urandom"};
    for(unsigned i=0;i<4;i++) {
        char source[40],target[sizeof(ROOT)+24];
        snprintf(source,sizeof(source),"/dev/%s",devices[i]);
        snprintf(target,sizeof(target),ROOT "/dev/%s",devices[i]);
#ifdef BROWSER_TESTING
        if(probe_gpu) require(close(open(target,O_CREAT|O_EXCL|O_WRONLY|O_CLOEXEC,0600)));
#endif
        require(mount(source,target,NULL,MS_BIND,NULL));
    }
    require(mkdir(ROOT "/run/cgroup",0700));
    require(mount("cgroup2",ROOT "/run/cgroup","cgroup2",MS_NOSUID|MS_NODEV|MS_NOEXEC,NULL));
    write_value(ROOT "/run/cgroup/cgroup.subtree_control","+memory +pids");
    const char *group=ROOT "/run/cgroup/radio4g-browser";
    if(access(group,F_OK)==0) {
        write_value(ROOT "/run/cgroup/radio4g-browser/cgroup.kill","1");
        require(rmdir(group));
    }
    require(mkdir(group,0700));
    const char *memory_limit="805306368";
#ifdef BROWSER_TESTING
    const char *budget=getenv("RADIO_BROWSER_MEMORY_MIB");
    if(budget && strcmp(budget,"768") && strcmp(budget,"1024")) fail();
    if(budget && !strcmp(budget,"1024")) memory_limit="1073741824";
    fprintf(stderr,"BROWSER_BUDGET bytes=%s\n",memory_limit);
#endif
    write_value(ROOT "/run/cgroup/radio4g-browser/memory.max",memory_limit);
    if(access(ROOT "/run/cgroup/radio4g-browser/memory.swap.max",F_OK)==0)
        write_value(ROOT "/run/cgroup/radio4g-browser/memory.swap.max","0");
    else if(access("/proc/swaps",F_OK)==0) fail(); /* Candidate has CONFIG_SWAP=n. */
    write_value(ROOT "/run/cgroup/radio4g-browser/memory.oom.group","1");
    write_value(ROOT "/run/cgroup/radio4g-browser/pids.max","256");
    require(unshare(CLONE_NEWPID|CLONE_NEWIPC|CLONE_NEWUTS));
    int gate[2]; require(pipe2(gate,O_CLOEXEC));
    pid_t child=fork(); require(child);
    if(!child) {
        close(gate[1]); char byte;
        require(prctl(PR_SET_PDEATHSIG,SIGKILL));
        if(read(gate[0],&byte,1)!=1) fail();
        close(gate[0]);
        init_process(); fail();
    }
    close(gate[0]);
    char pid[32]; snprintf(pid,sizeof(pid),"%ld",(long)child);
    write_value(ROOT "/run/cgroup/radio4g-browser/cgroup.procs",pid);
    if(write(gate[1],"x",1)!=1) fail();
    close(gate[1]);
    close(0); close(1);
    struct sigaction sa={.sa_handler=stop}; sigemptyset(&sa.sa_mask);
    require(sigaction(SIGTERM,&sa,NULL)); require(sigaction(SIGINT,&sa,NULL));
    int status=0;
#ifdef BROWSER_TESTING
    fprintf(stderr,"BROWSER_SUPERVISOR pid=%ld namespace_init=%ld clock_ticks=%ld\n",
            (long)getpid(),(long)child,sysconf(_SC_CLK_TCK));
    for(;;) {
        diagnostics(child,0);
        pid_t result=waitpid(child,&status,WNOHANG);
        if(result==child) break;
        if(result<0 && errno!=EINTR) fail();
        if(interrupted) kill(child,SIGKILL);
        struct timespec pause={0,500000000};
        nanosleep(&pause,NULL);
    }
    diagnostics(child,1);
    fprintf(stderr,"BROWSER_NAMESPACE_EXIT status=%d interrupted=%d\n",status,(int)interrupted);
#else
    while(waitpid(child,&status,0)<0) {
        if(errno!=EINTR) fail();
        if(interrupted) kill(child,SIGKILL);
    }
#endif
    /* A PID-namespace init exit synchronously kills all contained processes. */
    write_value(ROOT "/run/cgroup/radio4g-browser/cgroup.kill","1");
    require(rmdir(group));
    return WIFEXITED(status)?WEXITSTATUS(status):126;
}
