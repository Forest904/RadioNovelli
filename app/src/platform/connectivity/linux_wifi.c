#define _GNU_SOURCE
#include "src/platform/connectivity/linux_wifi.h"
#include "src/services/connected/connected_http.h"
#include "src/platform/workers/child_reap.h"
#include "src/platform/workers/thread_reap.h"
#include "src/platform/storage/persistent_state.h"
#include "src/platform/connectivity/wifi_profiles.h"
#include <errno.h>
#include <fcntl.h>
#include <linux/rtc.h>
#include <signal.h>
#include <spawn.h>
#include <stdio.h>
#include <string.h>
#include <sys/stat.h>
#include <sys/ioctl.h>
#include <sys/wait.h>
#include <time.h>
#include <unistd.h>
extern char **environ;
static unsigned long long now_ms(void)
{
    struct timespec t; clock_gettime(CLOCK_MONOTONIC,&t);
    return (unsigned long long)t.tv_sec*1000+(unsigned long long)t.tv_nsec/1000000;
}
static void pause_ms(void) { struct timespec t={0,20000000}; nanosleep(&t,NULL); }
static void wipe(void *p,size_t size) { volatile unsigned char *s=p; while(size--) *s++=0; }
static bool delay(linux_wifi_t *w,unsigned ms)
{
    unsigned long long end=now_ms()+ms;
    while(now_ms()<end) { if(atomic_load(&w->cancel)) return false; pause_ms(); }
    return true;
}
/* No shell interpolation; children have isolated process groups and no serial output. */
static pid_t spawn(char *const args[],int output)
{
    posix_spawn_file_actions_t files; posix_spawnattr_t attr; pid_t pid=0;
    posix_spawn_file_actions_init(&files); posix_spawnattr_init(&attr);
    posix_spawn_file_actions_addopen(&files,0,"/dev/null",O_RDONLY,0);
    if(output<0) posix_spawn_file_actions_addopen(&files,1,"/dev/null",O_WRONLY,0);
    else posix_spawn_file_actions_adddup2(&files,output,1);
    posix_spawn_file_actions_addopen(&files,2,"/dev/null",O_WRONLY,0);
    posix_spawnattr_setflags(&attr,POSIX_SPAWN_SETPGROUP);
    posix_spawnattr_setpgroup(&attr,0);
    int error=posix_spawnp(&pid,args[0],&files,&attr,args,environ);
    posix_spawn_file_actions_destroy(&files); posix_spawnattr_destroy(&attr);
    return error?0:pid;
}
static bool stop_child(pid_t *pid)
{
    return child_reap(pid,true,500,750);
}
static int run(linux_wifi_t *w,char *const args[],char *out,size_t cap,unsigned timeout,bool cancellable)
{
    int fds[2]; if(pipe(fds)) return -1;
    fcntl(fds[0],F_SETFD,FD_CLOEXEC); fcntl(fds[1],F_SETFD,FD_CLOEXEC);
    fcntl(fds[0],F_SETFL,O_NONBLOCK);
    pid_t child=spawn(args,fds[1]); close(fds[1]);
    if(!child) { close(fds[0]); return -1; }
    unsigned long long end=now_ms()+timeout; size_t used=0; int status=0,result=-1;
    if(cap) out[0]=0;
    for(;;) {
        char buffer[512]; ssize_t n;
        while((n=read(fds[0],buffer,sizeof(buffer)))>0) {
            if(cap && used<cap-1) {
                size_t count=(size_t)n; if(count>cap-1-used) count=cap-1-used;
                memcpy(out+used,buffer,count); used+=count; out[used]=0;
            }
        }
        pid_t ended=waitpid(child,&status,WNOHANG);
        if(ended==child) {
            /* Drain final bytes written immediately before exit. */
            while((n=read(fds[0],buffer,sizeof(buffer)))>0) if(cap && used<cap-1) {
                size_t count=(size_t)n; if(count>cap-1-used) count=cap-1-used;
                memcpy(out+used,buffer,count); used+=count; out[used]=0;
            }
            result=WIFEXITED(status)?WEXITSTATUS(status):-1; break;
        }
        if(ended<0 || now_ms()>=end || (cancellable && atomic_load(&w->cancel))) {
            (void)stop_child(&child); break;
        }
        pause_ms();
    }
    close(fds[0]); return result;
}
#define RUN(w,timeout,cancel,...) run(w,(char *const[]){__VA_ARGS__,NULL},NULL,0,timeout,cancel)
static bool cli(linux_wifi_t *w,const char *cmd,char *out,size_t size)
{
    return run(w,(char *const[]){"wpa_cli","-p/run/radio4g-wifi/ctrl","-iwlan0",(char *)cmd,NULL},
               out,size,2000,true)==0 && !strstr(out,"FAIL") && !strstr(out,"Could not connect");
}
static bool write_private(const char *path,const char *data,size_t length)
{
    int fd=open(path,O_WRONLY|O_CREAT|O_TRUNC|O_NOFOLLOW|O_CLOEXEC,0600);
    if(fd<0) return false;
    bool ok=fchmod(fd,0600)==0;
    while(ok && length) {
        ssize_t n=write(fd,data,length);
        if(n<0 && errno==EINTR) continue;
        if(n<=0) { ok=false; break; }
        data+=n; length-=(size_t)n;
    }
    if(close(fd)) ok=false;
    return ok;
}
static bool cleanup(linux_wifi_t *w)
{
    bool ok=stop_child(&w->dhcp);
    if(!stop_child(&w->supplicant)) ok=false;
    if(w->owned) {
        /* wlan0 only: Bluetooth/shared rails are untouched. */
        (void)RUN(w,1000,false,"route","del","default","dev","wlan0");
        if(RUN(w,6000,false,"ifconfig","wlan0","0.0.0.0")!=0 && access("/sys/class/net/wlan0",F_OK)==0) ok=false;
        if(RUN(w,6000,false,"ifconfig","wlan0","down")!=0 && access("/sys/class/net/wlan0",F_OK)==0) ok=false;
        if(w->resolver_saved) {
            if(w->resolver_existed) {
                if(!write_private("/etc/resolv.conf",w->resolver,w->resolver_length)) ok=false;
            } else if(unlink("/etc/resolv.conf") && errno!=ENOENT) ok=false;
            if(ok) w->resolver_saved=false;
        }
        if(unlink("/run/radio4g-wifi/wpa.conf") && errno!=ENOENT) ok=false;
        if(unlink("/run/radio4g-wifi/ctrl/wlan0") && errno!=ENOENT) ok=false;
        if(rmdir("/run/radio4g-wifi/ctrl") && errno!=ENOENT) ok=false;
        if(rmdir("/run/radio4g-wifi") && errno!=ENOENT) ok=false;
        static char *const modules[]={"wlcore","wl18xx","wlcore_sdio"};
        for(int i=2;i>=0;--i) if(w->loaded&(1u<<i)) {
            if(RUN(w,6000,false,"rmmod",modules[i])) ok=false;
            else w->loaded&=~(1u<<i);
        }
        /* Retain ownership on failure so close() can retry actual cleanup.
         * The fault stays latched; a retry never turns a kernel fault green. */
        if(ok) w->owned=false;
    }
    wipe(w->password,sizeof(w->password));
    w->result.connected=false; w->result.address[0]=0; w->result.connected_ssid[0]=0;
    w->result.negotiated[0]=0;
    w->result.internet=WIFI_INTERNET_IDLE;
    w->bssid[0]=0;
    if(!ok) w->cleanup_failed=true;
    return ok;
}
static bool prepare(linux_wifi_t *w)
{
    if(w->owned) return true;
    if(RUN(w,1000,true,"pidof","wpa_supplicant")==0 || RUN(w,1000,true,"pidof","udhcpc")==0) return false;
    /* Refuse stale ownership rather than deleting somebody else's credentials. */
    if(mkdir("/run/radio4g-wifi",0700)) return false;
    w->owned=true;
    static char *const names[]={"wlcore","wl18xx","wlcore_sdio"};
    for(unsigned i=0;i<3;++i) {
        char path[96]; snprintf(path,sizeof(path),"/sys/module/%s",names[i]);
        if(access(path,F_OK)==0) continue;
        snprintf(path,sizeof(path),"/modules/%s.ko",names[i]);
        if(RUN(w,3000,true,"insmod",path)) return false;
        w->loaded|=1u<<i;
    }
    /* SDIO probe and firmware startup can take longer than two seconds
     * after a POR. Wait for the actual netdev instead of unloading a
     * healthy driver while it is still probing. */
    for(unsigned i=0;i<100;++i) {
        if(access("/sys/class/net/wlan0",F_OK)==0) return true;
        if(!delay(w,100)) return false;
    }
    return false;
}
static bool start_supplicant(linux_wifi_t *w,const char *config)
{
    if(!stop_child(&w->supplicant)) { printf("WIFI_SUPPLICANT failed=stop\n"); return false; }
    if(!write_private("/run/radio4g-wifi/wpa.conf",config,strlen(config))) {
        printf("WIFI_SUPPLICANT failed=config_write\n"); return false;
    }
    /* Bringing the WL18xx interface up also boots its firmware. The command
     * can exceed the old 1.5 s bound. Keep a bounded startup and record the
     * actual duration to distinguish an ifup timeout from later failures. */
    unsigned long long ifup_started=now_ms();
    int ifup=RUN(w,6000,true,"ifconfig","wlan0","up");
    printf("WIFI_IFUP rc=%d elapsed_ms=%llu\n",ifup,now_ms()-ifup_started);
    if(ifup) return false;
    w->supplicant=spawn((char *const[]){"wpa_supplicant","-Dnl80211","-iwlan0",
                            "-c/run/radio4g-wifi/wpa.conf",NULL},-1);
    if(!w->supplicant) { printf("WIFI_SUPPLICANT failed=spawn\n"); return false; }
    char out[256];
    for(unsigned i=0;i<20;++i) {
        if(cli(w,"ping",out,sizeof(out)) && strstr(out,"PONG")) return true;
        if(!delay(w,100)) return false;
    }
    printf("WIFI_SUPPLICANT failed=control\n");
    return false;
}
static bool save_resolver(linux_wifi_t *w)
{
    int fd=open("/etc/resolv.conf",O_RDONLY|O_CLOEXEC);
    w->resolver_existed=fd>=0; w->resolver_length=0;
    if(fd<0) { if(errno!=ENOENT) return false; }
    else {
        ssize_t n=read(fd,w->resolver,sizeof(w->resolver)); close(fd);
        if(n<0 || n==(ssize_t)sizeof(w->resolver)) return false;
        w->resolver_length=(size_t)n;
    }
    w->resolver_saved=true; return true;
}
static bool publish_resolver(void)
{
    /* DHCP writes a root-owned RAM file. The Browser runs as uid 490 and
     * needs to read the DNS servers after the launcher binds this file. */
    int fd=open("/etc/resolv.conf",O_RDONLY|O_NOFOLLOW|O_CLOEXEC);
    struct stat st;
    bool ok=fd>=0 && !fstat(fd,&st) && S_ISREG(st.st_mode) &&
        st.st_size>0 && st.st_size<=1024 && !fchmod(fd,0644);
    if(fd>=0) close(fd);
    return ok;
}
static bool address(const char *status,char *out,size_t size)
{
    const char *p=strstr(status,"\nip_address=");
    if(p) p+=12;
    else if(!strncmp(status,"ip_address=",11)) p=status+11;
    if(!p) return false;
    size_t len=strcspn(p,"\r\n");
    if(!len || len>=size || (len==7 && !strncmp(p,"0.0.0.0",7))) return false;
    memcpy(out,p,len); out[len]=0; return true;
}
static bool note_bssid(linux_wifi_t *w,const char *status)
{
    const char *bssid=!strncmp(status,"bssid=",6)?status+6:strstr(status,"\nbssid=");
    if(bssid && *bssid=='\n') bssid+=7;
    if(!bssid || strcspn(bssid,"\r\n")!=17 || !strncmp(w->bssid,bssid,17)) return false;
    snprintf(w->bssid,sizeof(w->bssid),"%.17s",bssid);
    return true;
}
static void negotiated(linux_wifi_t *w,const char *status)
{
    const char *p=strstr(status,"\nkey_mgmt=");
    if(p) p+=10; else if(!strncmp(status,"key_mgmt=",9)) p=status+9;
    if(!p) { w->result.negotiated[0]=0; return; }
    size_t len=strcspn(p,"\r\n");
    /* Status is protocol data, never copy uncontrolled control characters. */
    if(len>40) len=40;
    for(size_t i=0;i<len;++i) if((unsigned char)p[i]<32 || (unsigned char)p[i]>126) return;
    snprintf(w->result.negotiated,sizeof(w->result.negotiated),"Autenticazione: %.*s",(int)len,p);
}
static bool credentials_files(const wifi_network_t *n)
{
    if(!wifi_is_enterprise(n)) return true;
    char path[200]; struct stat st;
    snprintf(path,sizeof(path),"/persist/radio4g-data/wifi-certificates/%s",n->certificate);
    if(lstat(path,&st) || !S_ISDIR(st.st_mode) || st.st_uid!=geteuid() || (st.st_mode&077)) return false;
    const char *names[]={"ca.pem","client.pem","key.pem"};
    for(unsigned i=0;i<(n->eap==WIFI_TLS?3u:1u);++i) {
        snprintf(path,sizeof(path),"/persist/radio4g-data/wifi-certificates/%s/%s",n->certificate,names[i]);
        if(lstat(path,&st) || !S_ISREG(st.st_mode) || st.st_uid!=geteuid() || (st.st_mode&077) ||
           st.st_size<=0 || st.st_size>65536) return false;
    }
    return true;
}
static bool enterprise_clock_ready(void)
{
    time_t now=time(NULL);
    if(now<1767225600) return false;
    int fd=open("/dev/rtc0",O_RDONLY|O_CLOEXEC); if(fd<0) return false;
    struct rtc_time rtc; unsigned voltage=0;
    bool ok=ioctl(fd,RTC_RD_TIME,&rtc)==0;
    if(ioctl(fd,RTC_VL_READ,&voltage)==0 && voltage) ok=false;
    close(fd); if(!ok) return false;
    struct tm value={.tm_year=rtc.tm_year,.tm_mon=rtc.tm_mon,.tm_mday=rtc.tm_mday,
        .tm_hour=rtc.tm_hour,.tm_min=rtc.tm_min,.tm_sec=rtc.tm_sec};
    long long delta=(long long)now-(long long)timegm(&value);
    return delta>=-5 && delta<=5;
}
static bool capability(linux_wifi_t *w,const char *kind,const char *required)
{
    char out[2048];
    if(run(w,(char *const[]){"wpa_cli","-p/run/radio4g-wifi/ctrl","-iwlan0","get_capability",(char *)kind,NULL},
        out,sizeof(out),2000,true)!=0) return false;
    char *save=NULL;
    for(char *p=strtok_r(out," \r\n\t",&save);p;p=strtok_r(NULL," \r\n\t",&save))
        if(!strcmp(p,required)) return true;
    return false;
}
static bool method_available(linux_wifi_t *w)
{
    const wifi_network_t *n=&w->network;
    /* Preserve the qualified WPA2 path. New methods require runtime evidence. */
    if(n->security==WIFI_WPA2 && !n->tkip) return true;
    if(!w->supplicant && !start_supplicant(w,"ctrl_interface=/run/radio4g-wifi/ctrl\nupdate_config=0\n")) return false;
    const char *akm=n->security==WIFI_SAE?"SAE":n->security==WIFI_TRANSITION?"WPA-PSK":
        n->security==WIFI_OWE?"OWE":n->security==WIFI_EAP?"WPA-EAP":n->security==WIFI_EAP3?"WPA-EAP-SHA256":
        n->security==WIFI_WPA || n->security==WIFI_WPA2?"WPA-PSK":"NONE";
    if(!capability(w,"key_mgmt",akm)) return false;
    if(wifi_is_enterprise(n) && !capability(w,"eap",n->eap==WIFI_TLS?"TLS":n->eap==WIFI_PEAP?"PEAP":"TTLS")) return false;
    if(n->security==WIFI_WEP && !capability(w,"group",strlen(w->password)==5 || strlen(w->password)==10?"WEP40":"WEP104")) return false;
    if((n->security==WIFI_WPA || n->tkip) && !capability(w,"pairwise","TKIP")) return false;
    return true;
}
static void *worker(void *context)
{
    linux_wifi_t *w=context; const char *error=NULL; char out[16384];
    if(w->action==WIFI_FORGET) {
        bool removed=false;
        if(cleanup(w)) {
            wifi_profiles_t saved={0};
            if(wifi_profiles_load("/persist/radio4g-data/v1",&saved) && radio_persist_begin()) {
                removed=wifi_profiles_forget("/persist/radio4g-data/v1",&saved,w->network.hex);
                radio_persist_published(removed);
                bool ended=radio_persist_end();
                removed=removed && ended && persist_result_success(radio_persist_last_result());
            }
            wipe(&saved,sizeof(saved));
            snprintf(w->result.message,sizeof(w->result.message),"%s",removed?
                "Disconnesso. Rete dimenticata.":"Disconnesso; salvataggio Dimentica non confermato.");
        }
        else error="Errore di chiusura Wi-Fi. Riavvio app necessario.";
    } else if(w->action==WIFI_STATUS) {
        if(!cli(w,"status",out,sizeof(out)) || !strstr(out,"wpa_state=COMPLETED") ||
           !address(out,w->result.address,sizeof(w->result.address)))
            error="Connessione persa. Seleziona la rete per riprovare.";
        else {
            negotiated(w,out);
            if(note_bssid(w,out) || strcmp(w->state.address,w->result.address)) {
                w->result.link_generation++;
                w->result.internet=WIFI_INTERNET_IDLE;
            }
        }
    } else if(w->action==WIFI_CHECK_INTERNET) {
        w->result.internet=wifi_portal_probe(&w->cancel);
        if(!atomic_load(&w->cancel) &&
           (!cli(w,"status",out,sizeof(out)) || !strstr(out,"wpa_state=COMPLETED") ||
            !address(out,w->result.address,sizeof(w->result.address)))) {
            error="Connessione persa. Seleziona la rete per riprovare.";
        } else if(!atomic_load(&w->cancel) &&
                   (note_bssid(w,out) || strcmp(w->state.address,w->result.address))) {
            w->result.link_generation++;
            w->result.internet=WIFI_INTERNET_IDLE;
        }
    } else {
        if(!prepare(w)) { printf("WIFI_STAGE failed=prepare\n"); error="Wi-Fi non disponibile o gia in uso."; }
        else if(w->action==WIFI_SCAN) {
            if(!w->supplicant && !start_supplicant(w,"ctrl_interface=/run/radio4g-wifi/ctrl\nupdate_config=0\n"))
                error="Impossibile avviare il Wi-Fi.";
            else if(!cli(w,"scan",out,sizeof(out)) || !delay(w,6000) || !cli(w,"scan_results",out,sizeof(out)))
                error="Ricerca reti non riuscita. Riprova.";
            else {
                wifi_parse_scan(out,&w->result);
                snprintf(w->result.message,sizeof(w->result.message),w->result.count?
                         "Seleziona una rete. %u reti trovate.":"Nessuna rete trovata. Riprova.",w->result.count);
            }
        } else if(w->action==WIFI_CONNECT) {
            char config[WIFI_CONFIG_SIZE];
            if(wifi_is_enterprise(&w->network) && !enterprise_clock_ready()) error="Ora non valida: regola Data e ora prima di Enterprise.";
            else if(!credentials_files(&w->network)) error="Certificati assenti o non validi. Importali da PC.";
            else if(!wifi_config(config,sizeof(config),&w->network,w->password)) error="Profilo Wi-Fi incompleto o credenziali non valide.";
            else if(!method_available(w)) error="Metodo di sicurezza non disponibile nel driver/supplicant corrente.";
            else if(!start_supplicant(w,config)) { printf("WIFI_STAGE failed=supplicant\n"); error="Avvio connessione non riuscito."; }
            wipe(config,sizeof(config));
            bool associated=false;
            if(!error) for(unsigned i=0;i<30;++i) {
                if(!cli(w,"status",out,sizeof(out))) break;
                if(strstr(out,"wpa_state=COMPLETED")) { negotiated(w,out); associated=true; break; }
                if(!delay(w,1000)) break;
            }
            if(!error && !associated) { printf("WIFI_STAGE failed=association\n"); error=wifi_is_enterprise(&w->network)?
                "Enterprise fallita: verifica identita, CA, dominio, certificati e ora.":
                "Autenticazione fallita: verifica credenziali, AP e compatibilita Wi-Fi."; }
            if(!error && !save_resolver(w)) error="Impossibile preparare la configurazione DNS.";
            if(!error) {
                /* Remain alive to renew leases; own and reap this exact process. */
                w->dhcp=spawn((char *const[]){"udhcpc","-f","-n","-i","wlan0","-s",
                    "/usr/bin/udhcpc-radio4g.sh","-t","5","-T","3",NULL},-1);
                bool have_ip=false;
                for(unsigned i=0;w->dhcp && i<20;++i) {
                    if(cli(w,"status",out,sizeof(out)) && strstr(out,"wpa_state=COMPLETED") &&
                       address(out,w->result.address,sizeof(w->result.address))) { have_ip=true; break; }
                    if(!delay(w,1000)) break;
                }
                if(!have_ip) { printf("WIFI_STAGE failed=dhcp\n"); error="Rete associata, ma nessun indirizzo IP ricevuto."; }
                else {
                    bool readable=false;
                    for(unsigned i=0;i<20 && !atomic_load(&w->cancel);++i) {
                        if(publish_resolver()) { readable=true; break; }
                        if(!delay(w,100)) break;
                    }
                    if(!readable) error="Configurazione DNS non leggibile dal Browser.";
                }
                if(!error) {
                    note_bssid(w,out);
                    w->result.connected=true;
                    w->result.internet=WIFI_INTERNET_IDLE;
                    w->result.link_generation++;
                    snprintf(w->result.connected_ssid,sizeof(w->result.connected_ssid),"%s",w->network.ssid);
                    int dns=RUN(w,5000,true,"nslookup","example.com");
                    snprintf(w->result.message,sizeof(w->result.message),dns==0?
                        "Connesso. IP e DNS verificati.":"Connesso alla rete locale. DNS non verificato.");
                    printf("WIFI_CONNECTED ip=%s dns=%u\n",w->result.address,dns==0);
                    if(!atomic_load(&w->cancel)) {
                        wifi_profiles_t saved={0};
                        bool loaded=wifi_profiles_load("/persist/radio4g-data/v1",&saved);
                        bool committed=false;
                        if(loaded && wifi_profiles_put(&saved,&w->network,w->password) && radio_persist_begin()) {
                            committed=wifi_profiles_save("/persist/radio4g-data/v1",&saved);
                            radio_persist_published(committed);
                            bool ended=radio_persist_end();
                            committed=committed && ended && persist_result_success(radio_persist_last_result());
                        }
                        printf("WIFI_PERSIST committed=%u\n",committed);
                        if(!committed) snprintf(w->result.message,sizeof(w->result.message),"%s",dns==0?
                            "Connesso. IP e DNS verificati. Salvataggio rete non riuscito.":
                            "Connesso alla rete locale. DNS non verificato. Profilo non salvato.");
                        wipe(&saved,sizeof(saved));
                    }
                }
            }
        }
    }
    if(atomic_load(&w->cancel)) {
        if(w->action==WIFI_CHECK_INTERNET) w->result.internet=WIFI_INTERNET_UNKNOWN;
        else error="Operazione annullata. Wi-Fi disconnesso.";
    }
    if(error) { (void)cleanup(w); snprintf(w->result.message,sizeof(w->result.message),"%s",error); }
    wipe(w->password,sizeof(w->password));
    w->result.fault=w->cleanup_failed;
    if(w->cleanup_failed) snprintf(w->result.message,sizeof(w->result.message),"Chiusura Wi-Fi incompleta. Riavvio app necessario.");
    w->result.busy=false;
    printf("WIFI_RESULT action=%u connected=%u count=%u safe=%u\n",w->action,w->result.connected,w->result.count,!w->cleanup_failed);
    atomic_store(&w->done,true); return NULL;
}
static bool request(void *context,wifi_action_t action,const wifi_network_t *network,const char *password)
{
    linux_wifi_t *w=context;
    char remembered[WIFI_SECRET_SIZE]={0}; wifi_network_t restored={0};
    if(action==WIFI_CONNECT && network && !password) {
        wifi_profiles_t saved={0};
        if(wifi_profiles_load("/persist/radio4g-data/v1",&saved))
            for(unsigned i=0;i<saved.count;++i)
                if(!strcmp(saved.entries[i].network.hex,network->hex) &&
                    saved.entries[i].network.security==network->security && saved.entries[i].network.tkip==network->tkip) {
                    restored=saved.entries[i].network; network=&restored;
                    snprintf(remembered,sizeof(remembered),"%s",saved.entries[i].password);
                    password=remembered; break;
                }
        wipe(&saved,sizeof(saved));
        if(!password && (network->security==WIFI_OPEN || network->security==WIFI_OWE)) password="";
    }
    if(w->running && action==WIFI_CHECK_INTERNET && w->state.connected) {
        if(w->action!=WIFI_CHECK_INTERNET) w->portal_check_pending=true;
        return true;
    }
    if(action==WIFI_FORGET && w->running) {
        if(w->action==WIFI_CHECK_INTERNET) w->forget_pending=true;
        atomic_store(&w->cancel,true);
        return true;
    }
    if(action==WIFI_CHECK_INTERNET && !w->state.connected) return false;
    if(w->running || w->cleanup_failed) { wipe(remembered,sizeof(remembered)); return false; }
    if(action==WIFI_CONNECT && !wifi_credentials_valid(network,password)) {
        if(password) snprintf(w->state.message,sizeof(w->state.message),"Profilo o credenziali non validi per questa sicurezza.");
        wipe(remembered,sizeof(remembered)); return false;
    }
    /* Replace a connection only after explicit Forget, avoiding stale DHCP state. */
    if(action==WIFI_CONNECT && w->state.connected) { wipe(remembered,sizeof(remembered)); return false; }
    w->action=action; w->result=w->state;
    if(network) w->network=*network;
    if(password) snprintf(w->password,sizeof(w->password),"%s",password);
    wipe(remembered,sizeof(remembered));
    atomic_store(&w->cancel,false); atomic_store(&w->done,false);
    if(pthread_create(&w->thread,NULL,worker,w)) { wipe(w->password,sizeof(w->password)); return false; }
    w->running=true;
    if(action==WIFI_CHECK_INTERNET) w->state.internet=WIFI_INTERNET_CHECKING;
    else if(action!=WIFI_STATUS) {
        w->state.busy=true;
        snprintf(w->state.message,sizeof(w->state.message),"%s",action==WIFI_SCAN?"Ricerca reti in corso...":
                 action==WIFI_CONNECT?"Connessione in corso...":"Disconnessione in corso...");
    }
    return true;
}
void linux_wifi_init(linux_wifi_t *w)
{
    memset(w,0,sizeof(*w)); atomic_init(&w->cancel,false); atomic_init(&w->done,false);
    snprintf(w->state.message,sizeof(w->state.message),"Tocca Cerca reti per attivare il Wi-Fi.");
}
bool linux_wifi_autoconnect(linux_wifi_t *w)
{
    wifi_profiles_t saved={0};
    if(!wifi_profiles_load("/persist/radio4g-data/v1",&saved) || !saved.count) { wipe(&saved,sizeof(saved)); return false; }
    const wifi_profile_t *entry=&saved.entries[saved.preferred];
    bool started=request(w,WIFI_CONNECT,&entry->network,entry->password);
    wipe(&saved,sizeof(saved));
    return started;
}
wifi_port_t linux_wifi_port(linux_wifi_t *w) { return (wifi_port_t){w,request}; }
bool linux_wifi_poll(linux_wifi_t *w)
{
    bool changed=false;
    if(w->running && atomic_load(&w->done)) {
        if(pthread_tryjoin_np(w->thread,NULL)) return false;
        w->running=false;
        changed=memcmp(&w->state,&w->result,sizeof(w->state))!=0;
        w->state=w->result; w->next_status=now_ms()+5000;
    }
    if(!w->running && w->forget_pending) {
        w->forget_pending=false; w->portal_check_pending=false;
        changed=request(w,WIFI_FORGET,NULL,NULL) || changed;
    } else if(!w->running && w->state.connected) {
        if(w->portal_check_pending || w->state.internet==WIFI_INTERNET_IDLE) {
            w->portal_check_pending=false;
            changed=request(w,WIFI_CHECK_INTERNET,NULL,NULL) || changed;
        } else if(now_ms()>=w->next_status) (void)request(w,WIFI_STATUS,NULL,NULL);
    }
    return changed;
}
bool linux_wifi_close(linux_wifi_t *w)
{
    atomic_store(&w->cancel,true);
    if(w->running) {
        if(!radio_thread_reap(w->thread,5000)) return false;
        w->running=false;
    }
    w->portal_check_pending=false; w->forget_pending=false;
    bool ok=cleanup(w) && !w->cleanup_failed;
    printf("UI_WIFI_CLEANUP release_confirmed=%u\n",ok); return ok;
}
