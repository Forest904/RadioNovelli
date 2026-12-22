#define _POSIX_C_SOURCE 200809L
#include "src/services/connected/connected_http.h"
#include "src/platform/connectivity/linux_wifi.h"
#include <assert.h>
#include <errno.h>
#include <fcntl.h>
#include <signal.h>
#include <spawn.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <time.h>
#include <unistd.h>
/* Exercise real worker/cancellation/file handling, replacing only the OS boundary.
 * No command or network interface on the host is touched. */
static char root[128];
static int output_fd=-1,scenario,commands,credentials_in_argv;
static pid_t next_pid=10000,daemon_pid[2];
static bool daemon_killed[2];
static int cli_status;
static bool fail_down_once;
static unsigned down_attempts;
int __real_open(const char *,int,...);
int __real_access(const char *,int);
int __real_mkdir(const char *,mode_t);
int __real_rmdir(const char *);
int __real_unlink(const char *);
int __real_clock_gettime(clockid_t,struct timespec *);
int __real_posix_spawn_file_actions_adddup2(posix_spawn_file_actions_t *,int,int);
static const char *mapped(const char *path,char *buffer,size_t size)
{
    if(!strncmp(path,"/run/radio4g-wifi",17)) snprintf(buffer,size,"%s%s",root,path+4);
    else if(!strcmp(path,"/etc/resolv.conf")) snprintf(buffer,size,"%s/resolv.conf",root);
    else return path;
    return buffer;
}
int __wrap_open(const char *path,int flags,...)
{
    mode_t mode=0; if(flags&O_CREAT) { va_list ap; va_start(ap,flags); mode=(mode_t)va_arg(ap,int); va_end(ap); }
    char buffer[256]; return __real_open(mapped(path,buffer,sizeof(buffer)),flags,mode);
}
int __wrap_access(const char *path,int mode)
{
    if(!strncmp(path,"/sys/module/",12) || !strcmp(path,"/sys/class/net/wlan0")) return 0;
    return __real_access(path,mode);
}
int __wrap_mkdir(const char *p,mode_t mode) { char b[256]; return __real_mkdir(mapped(p,b,sizeof(b)),mode); }
int __wrap_rmdir(const char *p) { char b[256]; return __real_rmdir(mapped(p,b,sizeof(b))); }
int __wrap_unlink(const char *p) { char b[256]; return __real_unlink(mapped(p,b,sizeof(b))); }
int __wrap_clock_gettime(clockid_t clock,struct timespec *t)
{
    int r=__real_clock_gettime(clock,t);
    if(clock==CLOCK_MONOTONIC) {
        unsigned long long ns=((unsigned long long)t->tv_sec*1000000000+t->tv_nsec)*20;
        t->tv_sec=(time_t)(ns/1000000000); t->tv_nsec=(long)(ns%1000000000);
    }
    return r;
}
int __wrap_posix_spawn_file_actions_adddup2(posix_spawn_file_actions_t *a,int fd,int target)
{ if(target==1) output_fd=fd; return __real_posix_spawn_file_actions_adddup2(a,fd,target); }
int __wrap_posix_spawnp(pid_t *pid,const char *file,const posix_spawn_file_actions_t *actions,
                       const posix_spawnattr_t *attr,char *const argv[],char *const env[])
{
    (void)actions; (void)attr; (void)env;
    ++commands; *pid=++next_pid; cli_status=0;
    for(unsigned i=0;argv[i];++i) if(strstr(argv[i],"s3cret")) ++credentials_in_argv;
    const char *reply="";
    if(!strcmp(file,"pidof")) cli_status=scenario==4?0:1;
    if(!strcmp(file,"ifconfig") && argv[2] && !strcmp(argv[2],"down")) {
        ++down_attempts;
        if(fail_down_once) { cli_status=1; fail_down_once=false; }
    }
    if(!strcmp(file,"wpa_supplicant")) {
        daemon_pid[0]=*pid; daemon_killed[0]=false;
        char path[256]; snprintf(path,sizeof(path),"%s/radio4g-wifi/wpa.conf",root);
        struct stat st; assert(stat(path,&st)==0 && (st.st_mode&0777)==0600);
    } else if(!strcmp(file,"udhcpc")) {
        daemon_pid[1]=*pid; daemon_killed[1]=false;
        char path[256]; snprintf(path,sizeof(path),"%s/resolv.conf",root);
        FILE *f=fopen(path,"w"); assert(f); fputs("nameserver 192.0.2.1\n",f); fclose(f);
        assert(chmod(path,0600)==0);
    } else if(!strcmp(file,"wpa_cli")) {
        const char *cmd=argv[3];
        if(!strcmp(cmd,"ping")) reply="PONG\n";
        else if(!strcmp(cmd,"scan")) reply="OK\n";
        else if(!strcmp(cmd,"scan_results")) reply="00:11:22:33:44:55\t2412\t-45\t[WPA2-PSK-CCMP][ESS]\tTest\n";
        else if(!strcmp(cmd,"get_capability")) reply=scenario==6?"WPA-PSK SAE OWE NONE\n":"\n";
        else if(!strcmp(cmd,"status")) reply=scenario==1?"wpa_state=SCANNING\n":
            scenario==2?"wpa_state=COMPLETED\n":scenario==6?"wpa_state=COMPLETED\nkey_mgmt=SAE\nip_address=192.0.2.123\n":
            "wpa_state=COMPLETED\nip_address=192.0.2.123\n";
    } else if(!strcmp(file,"nslookup") && scenario==3) cli_status=1;
    if(output_fd>=0 && *reply) assert(write(output_fd,reply,strlen(reply))==(ssize_t)strlen(reply));
    output_fd=-1;
    return 0;
}
pid_t __wrap_waitpid(pid_t pid,int *status,int options)
{
    (void)options;
    for(unsigned i=0;i<2;++i) if(pid==daemon_pid[i]) {
        if(!daemon_killed[i]) return 0;
        daemon_pid[i]=0; *status=0; return pid;
    }
    *status=cli_status<<8; return pid;
}
int __wrap_kill(pid_t pid,int signal)
{
    if(signal==0) {
        for(unsigned i=0;i<2;++i)
            if(-pid==daemon_pid[i]) return 0;
        errno=ESRCH; return -1;
    }
    assert(signal==SIGTERM || signal==SIGKILL);
    for(unsigned i=0;i<2;++i) if(-pid==daemon_pid[i]) daemon_killed[i]=true;
    return 0;
}
static void finish(linux_wifi_t *w)
{
    for(unsigned i=0;w->running && i<1000;++i) {
        struct timespec t={0,10000000}; nanosleep(&t,NULL); linux_wifi_poll(w);
    }
    assert(!w->running);
}
static void clean_files(void)
{
    char path[256]; snprintf(path,sizeof(path),"%s/radio4g-wifi",root); assert(access(path,F_OK)!=0);
    snprintf(path,sizeof(path),"%s/resolv.conf",root); assert(access(path,F_OK)!=0);
    assert(!daemon_pid[0] && !daemon_pid[1] && !credentials_in_argv);
}
static wifi_internet_t probe_result=WIFI_INTERNET_AVAILABLE;

wifi_internet_t __wrap_wifi_portal_probe(const atomic_bool *cancel)
{
    return atomic_load(cancel)?WIFI_INTERNET_UNKNOWN:probe_result;
}

int main(void)
{
    snprintf(root,sizeof(root),"/tmp/radio4g-wifi-test-XXXXXX"); assert(mkdtemp(root));
    wifi_network_t network={.supported=true}; assert(wifi_decode_ssid("Test",&network));
    for(scenario=0;scenario<5;++scenario) {
        linux_wifi_t w; linux_wifi_init(&w); wifi_port_t p=linux_wifi_port(&w);
        assert(!p.request(&w,WIFI_CONNECT,&network,"short")); assert(commands==0 || scenario>0);
        assert(p.request(&w,WIFI_CONNECT,&network,"s3cret-value")); finish(&w);
        if(scenario==0 || scenario==3) {
            assert(w.state.connected && !strcmp(w.state.address,"192.0.2.123"));
            char path[256]; snprintf(path,sizeof(path),"%s/resolv.conf",root);
            struct stat st; assert(stat(path,&st)==0 && (st.st_mode&0777)==0644);
            assert(strstr(w.state.message,scenario==0?"IP e DNS verificati":"DNS non verificato"));
            assert(!p.request(&w,WIFI_CONNECT,&network,"s3cret-value"));
        } else assert(!w.state.connected);
        assert(linux_wifi_close(&w)); clean_files();
    }
    scenario=0;
    linux_wifi_t w; linux_wifi_init(&w); wifi_port_t p=linux_wifi_port(&w);
    assert(p.request(&w,WIFI_SCAN,NULL,NULL)); finish(&w); assert(w.state.count==1);
    assert(p.request(&w,WIFI_FORGET,NULL,NULL)); finish(&w); clean_files();
    assert(p.request(&w,WIFI_SCAN,NULL,NULL));
    assert(!p.request(&w,WIFI_SCAN,NULL,NULL));
    assert(p.request(&w,WIFI_FORGET,NULL,NULL)); finish(&w);
    assert(!w.state.connected && strstr(w.state.message,"annullata"));
    assert(linux_wifi_close(&w)); clean_files();
    linux_wifi_init(&w); p=linux_wifi_port(&w);
    assert(p.request(&w,WIFI_CONNECT,&network,"s3cret-value")); finish(&w);
    fail_down_once=true; unsigned before=down_attempts;
    assert(!linux_wifi_close(&w) && w.owned && w.cleanup_failed);
    assert(!linux_wifi_close(&w) && !w.owned && down_attempts==before+2);
    clean_files(); /* retry cleaned resources, but the original fault remains visible */
    for(scenario=5;scenario<=6;++scenario) {
        linux_wifi_init(&w); p=linux_wifi_port(&w); network.security=WIFI_SAE;
        assert(p.request(&w,WIFI_CONNECT,&network,"s3cret")); finish(&w);
        if(scenario==5) assert(!w.state.connected && strstr(w.state.message,"Metodo di sicurezza non disponibile"));
        else assert(w.state.connected && strstr(w.state.negotiated,"SAE"));
        for(unsigned i=0;i<sizeof(w.password);++i) assert(!w.password[i]);
        assert(linux_wifi_close(&w)); clean_files();
    }
    scenario=6; linux_wifi_init(&w); p=linux_wifi_port(&w); network.security=WIFI_OPEN;
    probe_result=WIFI_INTERNET_PORTAL;
    assert(p.request(&w,WIFI_CONNECT,&network,NULL)); finish(&w); assert(w.state.connected);
    assert(w.state.internet==WIFI_INTERNET_PORTAL);
    unsigned generation=w.state.link_generation;
    probe_result=WIFI_INTERNET_UNKNOWN;
    assert(p.request(&w,WIFI_CHECK_INTERNET,NULL,NULL));
    assert(w.state.internet==WIFI_INTERNET_CHECKING);
    finish(&w);
    assert(w.state.connected && w.state.internet==WIFI_INTERNET_UNKNOWN);
    probe_result=WIFI_INTERNET_AVAILABLE;
    assert(p.request(&w,WIFI_CHECK_INTERNET,NULL,NULL)); finish(&w);
    assert(w.state.connected && w.state.internet==WIFI_INTERNET_AVAILABLE &&
           w.state.link_generation==generation);
    assert(linux_wifi_close(&w)); clean_files();
    assert(rmdir(root)==0);
    puts("Wi-Fi async contract: success, auth timeout, DHCP timeout, DNS failure, external owner, cancel and cleanup passed");
}
