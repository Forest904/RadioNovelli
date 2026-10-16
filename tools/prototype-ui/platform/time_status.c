#define _GNU_SOURCE
#include "platform/time_status.h"
#include <errno.h>
#include <fcntl.h>
#include <linux/rtc.h>
#include <arpa/inet.h>
#include <netdb.h>
#include <pthread.h>
#include <stdatomic.h>
#include <sys/socket.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/time.h>
#include <sys/ioctl.h>
#include <time.h>
#include <unistd.h>

static atomic_bool manual_valid;
static atomic_bool manual_attested;
static atomic_bool network_valid;
static atomic_int network_state;
static char last_error[128];
static bool boot_rtc_checked, boot_rtc_valid;
static unsigned selected_timezone;
bool time_auto_due(time_auto_t *s,uint64_t now_ms,bool online,int state)
{
    if(state==2) { s->next_ms=now_ms+12ULL*3600*1000; s->failures=0; return false; }
    if(!online || state==1 || now_ms<s->next_ms) return false;
    unsigned delay=60U << (s->failures<4?s->failures:4);
    if(delay>900) delay=900;
    s->next_ms=now_ms+(uint64_t)delay*1000;
    if(s->failures<4) s->failures++;
    return true;
}
void time_set_timezone(unsigned zone) { if(zone<=1) selected_timezone=zone; }
unsigned time_get_timezone(void) { return selected_timezone; }
static const char *marker_origin(void)
{
    long long wall,mono; char boot[80],source[40],current[80];
    FILE *f=fopen("/run/radio4g-time-trust","r");
    if(!f) return NULL;
    int n=fscanf(f,"%lld %lld %79s %39s",&wall,&mono,boot,source); fclose(f);
    if(n!=4) return NULL;
    f=fopen("/proc/sys/kernel/random/boot_id","r");
    if(!f) return NULL;
    int b=fscanf(f,"%79s",current); fclose(f);
    struct timespec tick; clock_gettime(CLOCK_MONOTONIC,&tick);
    long long elapsed=(long long)tick.tv_sec-mono;
    if(b!=1 || strcmp(boot,current) || elapsed<0 || elapsed>=86400 ||
       llabs((long long)time(NULL)-wall-elapsed)>5) return NULL;
    if(!strcmp(source,"ui-manual-confirmed")) return "Regolazione manuale attestata";
    if(!strcmp(source,"ui-network-ntp")) return "Rete NTP concorde";
    if(!strcmp(source,"serial")) return "Console seriale attestata";
    return NULL;
}
static void format_utc(time_t value,char *out,size_t size)
{
    struct tm tm;
    if(!gmtime_r(&value,&tm) || !strftime(out,size,"%Y-%m-%d %H:%M:%S UTC",&tm))
        snprintf(out,size,"ora assente");
}
bool time_parse_utc(const char *input,long long *epoch)
{
    int y,m,d,h,min; char tail;
    if(!input || strlen(input)!=16 || sscanf(input,"%4d-%2d-%2d %2d:%2d%c",&y,&m,&d,&h,&min,&tail)!=5 ||
       input[4]!='-' || input[7]!='-' || input[10]!=' ' || input[13]!=':' ||
       y<2020 || y>2099 || m<1 || m>12 || d<1 || d>31 || h>23 || min>59) return false;
    for(size_t i=0;i<16;i++) if(i!=4 && i!=7 && i!=10 && i!=13 && (input[i]<'0' || input[i]>'9')) return false;
    struct tm date={.tm_year=y-1900,.tm_mon=m-1,.tm_mday=d,.tm_hour=h,.tm_min=min};
    time_t value=timegm(&date);
    struct tm check;
    if(value<0 || !gmtime_r(&value,&check) || check.tm_year!=y-1900 || check.tm_mon!=m-1 ||
       check.tm_mday!=d || check.tm_hour!=h || check.tm_min!=min) return false;
    if(epoch) *epoch=(long long)value;
    return true;
}
static int last_sunday(int year,int month)
{
    struct tm end={.tm_year=year-1900,.tm_mon=month-1,.tm_mday=31};
    time_t day=timegm(&end);
    gmtime_r(&day,&end);
    return 31-end.tm_wday;
}
bool time_parse_italy(const char *input,long long *epoch)
{
    long long local;
    if(!time_parse_utc(input,&local)) return false;
    time_t naive=(time_t)local; struct tm t; gmtime_r(&naive,&t);
    int year=t.tm_year+1900,month=t.tm_mon+1,day=t.tm_mday,hour=t.tm_hour;
    int offset=1;
    if(month>3 && month<10) offset=2;
    else if(month==3) {
        int change=last_sunday(year,3);
        if(day>change || (day==change && hour>=3)) offset=2;
        if(day==change && hour==2) return false; /* Spring gap. */
    } else if(month==10) {
        int change=last_sunday(year,10);
        if(day<change || (day==change && hour<2)) offset=2;
        if(day==change && hour==2) return false; /* Ambiguous autumn hour. */
    }
    if(epoch) *epoch=local-offset*3600LL;
    return true;
}
static void format_italy(time_t value,char *out,size_t size)
{
    struct tm utc; gmtime_r(&value,&utc);
    int year=utc.tm_year+1900,month=utc.tm_mon+1,day=utc.tm_mday;
    bool summer=(month>3 && month<10) ||
        (month==3 && (day>last_sunday(year,3) || (day==last_sunday(year,3) && utc.tm_hour>=1))) ||
        (month==10 && (day<last_sunday(year,10) || (day==last_sunday(year,10) && utc.tm_hour<1)));
    time_t local=value+(summer?7200:3600); struct tm shown;
    if(!gmtime_r(&local,&shown) || !strftime(out,size,"%Y-%m-%d %H:%M:%S",&shown))
        snprintf(out,size,"ora assente");
    else snprintf(out+strlen(out),size-strlen(out)," %s",summer?"CEST":"CET");
}
static void boot_status(void)
{
    if(boot_rtc_checked) return;
    boot_rtc_checked=true;
    FILE *f=fopen("/sys/class/rtc/rtc0/hctosys","r");
    int value=0;
    if(f) { boot_rtc_valid=fscanf(f,"%d",&value)==1 && value==1; fclose(f); }
}
void time_status_read(time_status_t *s)
{
    boot_status(); memset(s,0,sizeof(*s));
    time_t now=time(NULL); format_utc(now,s->os,sizeof(s->os));
    if(selected_timezone) format_utc(now,s->local,sizeof(s->local));
    else format_italy(now,s->local,sizeof(s->local));
    const char *marked=marker_origin();
    int nstate=atomic_load(&network_state);
    snprintf(s->source,sizeof(s->source),"%s",marked?marked:atomic_load(&network_valid)?"Rete NTP (3 server)":manual_valid?"Regolazione manuale":boot_rtc_valid?"RTC accettato al boot":"Origine non verificata");
    snprintf(s->validity,sizeof(s->validity),"%s",nstate==1?"Sincronizzazione rete in corso":atomic_load(&network_valid)?(manual_attested?"Rete concorde: HTTPS abilitato 24 h":"Rete concorde: HTTPS non attestato"):
        manual_valid?(manual_attested?"Manuale attestata: HTTPS abilitato 24 h":"Manuale: conferma necessaria per HTTPS"):
        boot_rtc_valid?"RTC valido al boot; retention non qualificata":"Ora non attendibile per HTTPS");
    int fd=open("/dev/rtc0",O_RDONLY|O_CLOEXEC);
    if(fd>=0) {
        struct rtc_time rtc;
        if(ioctl(fd,RTC_RD_TIME,&rtc)==0) {
            struct tm value={.tm_year=rtc.tm_year,.tm_mon=rtc.tm_mon,.tm_mday=rtc.tm_mday,
                .tm_hour=rtc.tm_hour,.tm_min=rtc.tm_min,.tm_sec=rtc.tm_sec};
            format_utc(timegm(&value),s->rtc,sizeof(s->rtc)); s->rtc_available=true;
        } else snprintf(s->rtc,sizeof(s->rtc),"Lettura fallita (%d)",errno);
        close(fd);
    } else snprintf(s->rtc,sizeof(s->rtc),"Non disponibile (%d)",errno);
    if(nstate!=1) snprintf(s->error,sizeof(s->error),"%s",last_error);
    /* U15 still requires an independently checked, per-boot time attestation. */
    if(marked) snprintf(s->validity,sizeof(s->validity),"Ora attestata per HTTPS (max 24 h dal controllo)");
    s->trusted=marked!=NULL;
}
static bool time_set_epoch(long long epoch,time_status_t *s)
{
    time_t seconds=(time_t)epoch;
    struct tm utc; gmtime_r(&seconds,&utc);
    struct rtc_time rtc={.tm_year=utc.tm_year,.tm_mon=utc.tm_mon,.tm_mday=utc.tm_mday,
        .tm_hour=utc.tm_hour,.tm_min=utc.tm_min,.tm_sec=0};
    int fd=open("/dev/rtc0",O_RDWR|O_CLOEXEC);
    if(fd<0) { snprintf(last_error,sizeof(last_error),"RTC non disponibile (%d); ora Linux invariata.",errno); time_status_read(s); return false; }
    if(ioctl(fd,RTC_SET_TIME,&rtc)<0) {
        snprintf(last_error,sizeof(last_error),"Scrittura RTC fallita (%d); ora Linux invariata.",errno);
        close(fd); time_status_read(s); return false;
    }
    struct rtc_time check;
    if(ioctl(fd,RTC_RD_TIME,&check)<0 || check.tm_year!=rtc.tm_year || check.tm_mon!=rtc.tm_mon ||
       check.tm_mday!=rtc.tm_mday || check.tm_hour!=rtc.tm_hour || check.tm_min!=rtc.tm_min) {
        snprintf(last_error,sizeof(last_error),"Rilettura RTC fallita o diversa; ora Linux invariata.");
        close(fd); time_status_read(s); return false;
    }
    close(fd);
    if(unlink("/run/radio4g-time-trust") && errno!=ENOENT) {
        snprintf(last_error,sizeof(last_error),"RTC scritto, marker HTTPS precedente non rimosso.");
        time_status_read(s); return false;
    }
    struct timespec ts={.tv_sec=seconds};
    if(clock_settime(CLOCK_REALTIME,&ts)<0) {
        snprintf(last_error,sizeof(last_error),"RTC scritto, ma ora Linux non aggiornata (%d).",errno);
        time_status_read(s); return false;
    }
    manual_valid=true; atomic_store(&network_valid,false); manual_attested=false; last_error[0]=0;
    time_status_read(s);
    printf("UI_TIME_SET source=manual rtc_write_read=ok os_set=ok https_trusted=0\n");
    return true;
}
bool time_set_manual(const char *input,time_status_t *s)
{
    if(time_network_state()==1 || time_network_state()==2) { time_status_read(s); return false; }
    long long epoch;
    if(!time_parse_utc(input,&epoch)) {
        snprintf(last_error,sizeof(last_error),"Data/ora UTC non valida. Usa AAAA-MM-GG HH:MM.");
        time_status_read(s); return false;
    }
    return time_set_epoch(epoch,s);
}
bool time_set_local(const char *input,time_status_t *s)
{
    if(time_network_state()==1 || time_network_state()==2) { time_status_read(s); return false; }
    long long epoch;
    if(!(selected_timezone?time_parse_utc(input,&epoch):time_parse_italy(input,&epoch))) {
        snprintf(last_error,sizeof(last_error),"Ora locale non valida o ambigua nel cambio d'ora.");
        time_status_read(s); return false;
    }
    return time_set_epoch(epoch,s);
}
bool time_manual_ready(void)
{
    if(time_network_state()==1) return false;
    if(!manual_valid && !atomic_load(&network_valid)) return false;
    int fd=open("/dev/rtc0",O_RDONLY|O_CLOEXEC);
    if(fd<0) return false;
    struct rtc_time rtc;
    bool okay=ioctl(fd,RTC_RD_TIME,&rtc)==0;
    close(fd);
    if(!okay) return false;
    struct tm value={.tm_year=rtc.tm_year,.tm_mon=rtc.tm_mon,.tm_mday=rtc.tm_mday,
        .tm_hour=rtc.tm_hour,.tm_min=rtc.tm_min,.tm_sec=rtc.tm_sec};
    long long difference=(long long)time(NULL)-(long long)timegm(&value);
    return difference>=-5 && difference<=5;
}
void time_manual_attested(bool success)
{
    if(time_network_state()==1 || time_network_state()==2) return;
    manual_attested=success;
    snprintf(last_error,sizeof(last_error),"%s",success?"":"Attestazione fallita: rileggi RTC e ora Linux.");
}
static bool ntp_sample(const char *host,long long *epoch)
{
    struct addrinfo hint={.ai_family=AF_INET,.ai_socktype=SOCK_DGRAM},*address=NULL;
    if(getaddrinfo(host,"123",&hint,&address)) return false;
    int fd=socket(address->ai_family,address->ai_socktype|SOCK_CLOEXEC,address->ai_protocol);
    bool okay=false;
    if(fd>=0) {
        struct timeval timeout={.tv_sec=3};
        setsockopt(fd,SOL_SOCKET,SO_RCVTIMEO,&timeout,sizeof(timeout));
        unsigned char request[48]={0},reply[48]; request[0]=0x23;
        struct timespec nonce; clock_gettime(CLOCK_MONOTONIC,&nonce);
        memcpy(request+40,&nonce,sizeof(nonce)>8?8:sizeof(nonce));
        if(connect(fd,address->ai_addr,address->ai_addrlen)==0 &&
           send(fd,request,sizeof(request),0)==sizeof(request)) {
            ssize_t n=recv(fd,reply,sizeof(reply),0);
            if(n==48 && (reply[0]&7)==4 && (reply[0]>>6)!=3 && reply[1]>=1 && reply[1]<=15 &&
               (reply[0]&0x38)>=0x18 && memcmp(reply+24,request+40,8)==0) {
                unsigned long seconds=(unsigned long)reply[40]<<24 | (unsigned long)reply[41]<<16 |
                    (unsigned long)reply[42]<<8 | reply[43];
                long long unix_time=(long long)seconds-2208988800LL;
                if(unix_time>=1767225600LL && unix_time<=2145916800LL) { *epoch=unix_time; okay=true; }
            }
        }
        close(fd);
    }
    freeaddrinfo(address); return okay;
}
static void *network_worker(void *unused)
{
    (void)unused;
    const char *hosts[]={"time.cloudflare.com","time.google.com","pool.ntp.org"};
    long long samples[3]; unsigned count=0;
    for(unsigned i=0;i<3;i++) if(ntp_sample(hosts[i],&samples[count])) count++;
    if(count<2) {
        snprintf(last_error,sizeof(last_error),"Rete assente o meno di due risposte NTP valide.");
        atomic_store(&network_state,-1); return NULL;
    }
    long long chosen=0; bool agree=false;
    for(unsigned i=0;i<count;i++) for(unsigned j=i+1;j<count;j++)
        if(llabs(samples[i]-samples[j])<=2) { chosen=(samples[i]+samples[j])/2; agree=true; }
    if(!agree) {
        snprintf(last_error,sizeof(last_error),"Server NTP discordi; ora invariata.");
        atomic_store(&network_state,-1); return NULL;
    }
    time_t seconds=(time_t)chosen; struct tm utc; gmtime_r(&seconds,&utc);
    struct rtc_time rtc={.tm_year=utc.tm_year,.tm_mon=utc.tm_mon,.tm_mday=utc.tm_mday,
        .tm_hour=utc.tm_hour,.tm_min=utc.tm_min,.tm_sec=utc.tm_sec};
    int fd=open("/dev/rtc0",O_RDWR|O_CLOEXEC);
    if(fd<0 || ioctl(fd,RTC_SET_TIME,&rtc)<0) {
        snprintf(last_error,sizeof(last_error),"Rete valida, scrittura RTC fallita; ora Linux invariata.");
        if(fd>=0) close(fd);
        atomic_store(&network_state,-1); return NULL;
    }
    struct rtc_time readback;
    bool rtc_ok=ioctl(fd,RTC_RD_TIME,&readback)==0 && readback.tm_year==rtc.tm_year &&
        readback.tm_mon==rtc.tm_mon && readback.tm_mday==rtc.tm_mday &&
        readback.tm_hour==rtc.tm_hour && readback.tm_min==rtc.tm_min;
    close(fd);
    if(!rtc_ok) {
        snprintf(last_error,sizeof(last_error),"Rilettura RTC fallita; ora Linux invariata.");
        atomic_store(&network_state,-1); return NULL;
    }
    if(unlink("/run/radio4g-time-trust") && errno!=ENOENT) {
        snprintf(last_error,sizeof(last_error),"RTC scritto, marker HTTPS precedente non rimosso.");
        atomic_store(&network_state,-1); return NULL;
    }
    struct timespec ts={.tv_sec=seconds};
    if(clock_settime(CLOCK_REALTIME,&ts)) {
        snprintf(last_error,sizeof(last_error),"RTC scritto, ora Linux non aggiornata.");
        atomic_store(&network_state,-1); return NULL;
    }
    atomic_store(&network_valid,true); manual_valid=false; manual_attested=false; last_error[0]=0;
    atomic_store(&network_state,2); return NULL;
}
bool time_network_start(void)
{
    if(atomic_load(&network_state)==1 || atomic_load(&network_state)==2) return false;
    atomic_store(&network_state,1); last_error[0]=0;
    pthread_t worker;
    if(pthread_create(&worker,NULL,network_worker,NULL)) {
        snprintf(last_error,sizeof(last_error),"Avvio sincronizzazione fallito.");
        atomic_store(&network_state,-1); return false;
    }
    pthread_detach(worker); return true;
}
int time_network_state(void) { return atomic_load(&network_state); }
void time_network_finished(bool attested)
{
    manual_attested=attested; atomic_store(&network_state,0);
    if(!attested) snprintf(last_error,sizeof(last_error),"Ora aggiornata; attestazione HTTPS fallita.");
}
