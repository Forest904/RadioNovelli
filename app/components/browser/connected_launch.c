#define _GNU_SOURCE
#include "src/services/connected/connected_client.h"
#include "src/platform/storage/persist_file.h"
#include "loop-image.h"
#include "wayland_runtime.h"
#include <cJSON.h>
#include <openssl/pem.h>
#include <sched.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/mount.h>
#include <sys/stat.h>
#include <sys/wait.h>
#include <time.h>
#include <unistd.h>

/* The installed launcher binds its three root-owned controls into the sandbox.
 * Extend that copy in a private namespace for this invocation only. */
#define CONTROL_DIR "/usr/share/radio4g-browser"
#define CONTROL CONTROL_DIR "/cdp.py"
#define BROWSER_HOSTS "/opt/radio4g-browser/etc/hosts"
static char overlay_dir[64];
static volatile sig_atomic_t wayland_stop;
static void stop_wayland(int signal) { (void)signal; wayland_stop=1; }
static const unsigned char staging_script[]={
#include "staging_trust.inc"
};
static const unsigned char youtube_cdp[]={
#include "youtube_cdp.inc"
};
static const unsigned char youtube_bridge[]={
#include "youtube_bridge.inc"
};
static const unsigned char youtube_url[]={
#include "youtube_url.inc"
};
static void browser_notice(const char *stage,int error)
{
    fprintf(stderr,"BROWSER_SEARCH_%s errno=%d\n",stage,error);
    int fd=open("/dev/console",O_WRONLY|O_CLOEXEC);
    if(fd>=0) { dprintf(fd,"BROWSER_SEARCH_%s errno=%d\n",stage,error); close(fd); }
}
static bool append_staging_cert(int fd,const char *path)
{
    BIO *bio=BIO_new_file(path,"r");
    X509 *cert=bio?PEM_read_bio_X509(bio,NULL,NULL,NULL):NULL;
    unsigned char *der=NULL;
    int len=cert?i2d_X509(cert,&der):0;
    X509_free(cert);
    BIO_free(bio);
    char *hex=len>0 && len<=32768?OPENSSL_buf2hexstr(der,len):NULL;
    bool ok=hex && persist_write_all(fd,"\n",1) &&
        persist_write_all(fd,staging_script,sizeof(staging_script)) &&
        dprintf(fd,"\ninstall_staging_cert(bytes.fromhex('%s'.replace(':','')))\n",hex)>0;
    OPENSSL_free(hex);
    OPENSSL_free(der);
    return ok;
}
static const char bridge_extension[]=
    "\n_radio_call = Chromium.call\n"
    "def _radio_session_call(self,method,params=None,session=None,timeout=10):\n"
    "    if method == 'Page.navigate' and (params or {}).get('url') == 'https://radio4g.invalid/youtube/':\n"
    "        cookie = _radio_call(self,'Network.setCookie',{'name':'sessionid','value':_radio_cookie,'url':_radio_origin,'path':'/','secure':True,'httpOnly':True,'sameSite':'Lax'},session,timeout)\n"
    "        if not cookie.get('success'): raise RuntimeError('Sessione non disponibile')\n"
    "        params={'url':_radio_origin+'/youtube/'}\n"
    "    return _radio_call(self,method,params,session,timeout)\n"
    "Chromium.call=_radio_session_call\n";
static bool copy_control(const char *name,const char *directory)
{
    char source[128],target[128],buffer[4096];
    snprintf(source,sizeof(source),CONTROL_DIR "/%s",name);
    snprintf(target,sizeof(target),"%s/%s",directory,name);
    int in=open(source,O_RDONLY|O_NOFOLLOW|O_CLOEXEC);
    struct stat st;
    bool ok=in>=0 && !fstat(in,&st) && S_ISREG(st.st_mode) && !st.st_uid &&
        !(st.st_mode&022) && st.st_size>0 && st.st_size<=128*1024;
    int out=ok?open(target,O_WRONLY|O_CREAT|O_EXCL|O_CLOEXEC,0444):-1;
    ok=ok && out>=0;
    while(ok) {
        ssize_t n=read(in,buffer,sizeof(buffer));
        if(n<0 && errno==EINTR) continue;
        if(n<=0) { ok=n==0; break; }
        ok=persist_write_all(out,buffer,(size_t)n);
    }
    if(in>=0) close(in);
    if(out>=0) { if(fchmod(out,0444)<0) ok=false; close(out); }
    return ok;
}

static bool write_control(const char *name,const char *directory,const unsigned char *data,size_t size)
{
    char path[128];
    snprintf(path,sizeof(path),"%s/%s",directory,name);
    int fd=open(path,O_WRONLY|O_CREAT|O_EXCL|O_CLOEXEC,0444);
    if(fd<0) return false;
    bool ok=persist_write_all(fd,data,size) && !fchmod(fd,0444);
    return !close(fd) && ok;
}

static bool attach_staging_hosts(const connected_config_t *cfg,const char *directory)
{
    if(!cfg->staging) return true;
    unsigned a,b,c,d,port;
    int end=0;
    if(sscanf(cfg->origin,"https://%u-%u-%u-%u.sslip.io:%u%n",
              &a,&b,&c,&d,&port,&end)!=5 || !end || cfg->origin[end] ||
       a>255 || b>255 || c>255 || d>255 || !port || port>65535) return true;
    char path[128];
    snprintf(path,sizeof(path),"%s/hosts",directory);
    int fd=open(path,O_WRONLY|O_CREAT|O_EXCL|O_CLOEXEC,0600);
    bool ok=fd>=0 && dprintf(fd,"127.0.0.1 localhost\n::1 localhost\n"
        "%u.%u.%u.%u %u-%u-%u-%u.sslip.io\n",a,b,c,d,a,b,c,d)>0 &&
        !fchmod(fd,0444);
    if(fd>=0) close(fd);
    struct stat st;
    ok=ok && !lstat(BROWSER_HOSTS,&st) && S_ISREG(st.st_mode) && !st.st_uid;
    return ok && !mount(path,BROWSER_HOSTS,NULL,MS_BIND,NULL) &&
        !mount(NULL,BROWSER_HOSTS,NULL,MS_REMOUNT|MS_BIND|MS_RDONLY|MS_NOSUID|MS_NODEV,NULL);
}

static bool attach(const connected_config_t *cfg,const char *cookie,int runtime)
{
    bool youtube=cookie==NULL;
    int src=youtube?-1:open(CONTROL,O_RDONLY|O_NOFOLLOW|O_CLOEXEC);
    struct stat st;
    bool ok=youtube || (src>=0 && !fstat(src,&st) && S_ISREG(st.st_mode) && !st.st_uid &&
        !(st.st_mode&022) && st.st_size>0 && st.st_size<=128*1024);
    char directory[]="/tmp/radio4g-browser-controls.XXXXXX";
    ok=ok && mkdtemp(directory)!=NULL;
    bool created=ok;
    if(ok) ok=unshare(CLONE_NEWNS)==0 &&
        mount(NULL,"/",NULL,MS_REC|MS_PRIVATE,NULL)==0 &&
        mount("tmpfs",directory,"tmpfs",MS_NOSUID|MS_NODEV|MS_NOEXEC,
              "size=256k,mode=0700")==0;
    if(ok && runtime>=0) ok=browser_mount_loop_image(runtime,"/opt/radio4g-browser")==0;
    char temporary[128];
    snprintf(temporary,sizeof(temporary),"%s/cdp.py",directory);
    int fd=ok?open(temporary,O_WRONLY|O_CREAT|O_EXCL|O_CLOEXEC,0444):-1;
    char buf[4096];
    if(youtube && fd>=0) ok=persist_write_all(fd,youtube_cdp,sizeof(youtube_cdp));
    while(!youtube && ok && fd>=0) {
        ssize_t n=read(src,buf,sizeof(buf));
        if(n<0 && errno==EINTR) continue;
        if(n<=0) { ok=n==0; break; }
        ok=persist_write_all(fd,buf,(size_t)n);
    }
    if(src>=0) close(src);
    ok=ok && fd>=0;
    if(!ok) browser_notice("SOURCE",errno);
    if(ok && cfg->staging && cfg->ca_file[0]) ok=append_staging_cert(fd,cfg->ca_file);
    if(!ok) browser_notice("CERT",errno);
    cJSON *origin=cJSON_CreateString(cfg->origin);
    char *quoted=cJSON_PrintUnformatted(origin);
    if(youtube) {
        ok=ok && quoted && dprintf(fd,"\nYOUTUBE_PAGE = %s + '/youtube/player/'\n",quoted)>0;
        const char *capture=getenv("RADIO_YOUTUBE_CAPTURE");
        if(capture && (!strcmp(capture,"1024x480") || !strcmp(capture,"854x480") ||
                       !strcmp(capture,"640x360")))
            ok=ok && dprintf(fd,"YOUTUBE_CAPTURE = '%s'\n",capture)>0;
        const char *interval=getenv("RADIO_YOUTUBE_FRAME_MS");
        if(interval && strspn(interval,"0123456789")==strlen(interval) && strlen(interval)<=3) {
            long value=strtol(interval,NULL,10);
            if(value>=33 && value<=200) ok=ok && dprintf(fd,"YOUTUBE_FRAME_MS = %ld\n",value)>0;
        }
    } else
        ok=ok && quoted && dprintf(fd,"\n_radio_origin=%s\n_radio_cookie='%s'\n",quoted,cookie)>0 &&
            persist_write_all(fd,bridge_extension,sizeof(bridge_extension)-1);
    ok=ok && !fchmod(fd,0444);
    free(quoted); cJSON_Delete(origin);
    if(!ok) browser_notice("EXTENSION",errno);
    if(ok && youtube) ok=write_control("bridge.py",directory,youtube_bridge,sizeof(youtube_bridge)) &&
        write_control("url.py",directory,youtube_url,sizeof(youtube_url));
    if(ok && !youtube) ok=copy_control("bridge.py",directory) && copy_control("url.py",directory);
    if(ok) ok=copy_control("asound.conf",directory) && !chmod(directory,0755);
    bool bound=false;
    if(ok) {
        bound=mount(directory,CONTROL_DIR,NULL,MS_BIND,NULL)==0;
        ok=bound;
        if(!ok) browser_notice("BIND",errno);
    }
    if(ok) {
        ok=attach_staging_hosts(cfg,directory);
        if(!ok) browser_notice("HOSTS",errno);
    }
    if(fd>=0) close(fd);
    if(ok) snprintf(overlay_dir,sizeof(overlay_dir),"%s",directory);
    else if(created) {
        if(bound) umount2(CONTROL_DIR,MNT_DETACH);
        umount2(directory,MNT_DETACH);
        rmdir(directory);
    }
    return ok;
}
int connected_browser_launch(bool youtube,bool wayland)
{
    extern int radio4g_browser_wayland_launch(void);
    connected_config_t cfg;
    bool configured=connected_config_read("/persist/radio4g-data/connected.json",&cfg) &&
        !strncmp(cfg.origin,"https://",8);
    bool prepared=false;
    int runtime=wayland?youtube_runtime_open():-1;
    if(configured && youtube && (!wayland || runtime>=0)) prepared=attach(&cfg,NULL,runtime);
    if(runtime>=0) close(runtime);
    if(configured && !youtube) {
        char url[300]; snprintf(url,sizeof(url),"%s/youtube/",cfg.origin);
        connected_request_t req={.url=url,.bearer=cfg.token,.ca_file=cfg.ca_file[0]?cfg.ca_file:NULL,.limit=65536};
        connected_reply_t reply={0};
        bool bootstrapped=connected_http(&req,&reply) && reply.status==200 && reply.session[0];
        if(!bootstrapped) browser_notice("BOOTSTRAP",(int)reply.status);
        else if(!attach(&cfg,reply.session,-1)) browser_notice("ATTACH",errno);
        else browser_notice("READY",0);
        connected_reply_close(&reply);
    }
    explicit_bzero(&cfg,sizeof(cfg));
    if(youtube && !prepared) {
        browser_notice(configured?"PREPARE_FAILED":"CONFIG_UNAVAILABLE",0);
        return 125;
    }
    if(youtube) browser_notice("PREPARED",0);
    if(wayland) {
        struct sigaction action={.sa_handler=stop_wayland};
        sigemptyset(&action.sa_mask);
        if(sigaction(SIGTERM,&action,NULL)) return 125;
    }
    pid_t child=fork();
    if(child<0) return 125;
    if(child==0) {
        if(wayland) _exit(radio4g_browser_wayland_launch());
        const char *diagnostics=getenv("RADIO_BROWSER_DIAGNOSTICS");
        const char *launcher=youtube && diagnostics && !strcmp(diagnostics,"1")?
            "/usr/bin/radio4g-browser-launch-diag":"/usr/bin/radio4g-browser-launch";
        execl(launcher,launcher,(char *)NULL);
        if(youtube) browser_notice("EXEC_FAILED",errno);
        _exit(125);
    }
    int status;
    for(;;) {
        if(wayland_stop) {
            (void)kill(child,SIGTERM);
            wayland_stop=0;
        }
        pid_t result=waitpid(child,&status,wayland?WNOHANG:0);
        if(result==child) break;
        if(result<0 && errno!=EINTR) return 125;
        if(wayland && !result) {
            const struct timespec pause={.tv_nsec=20000000};
            nanosleep(&pause,NULL);
        }
    }
    if(youtube) fprintf(stderr,"BROWSER_LAUNCH_EXIT exit=%d signal=%d\n",
        WIFEXITED(status)?WEXITSTATUS(status):-1,WIFSIGNALED(status)?WTERMSIG(status):0);
    if(overlay_dir[0]) {
        umount2(CONTROL_DIR,MNT_DETACH);
        umount2(overlay_dir,MNT_DETACH);
        rmdir(overlay_dir);
    }
    return WIFEXITED(status)?WEXITSTATUS(status):125;
}

