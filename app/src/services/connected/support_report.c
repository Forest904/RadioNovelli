#define _GNU_SOURCE
#include "src/services/connected/support_report.h"
#include "src/services/connected/connected_client.h"
#include <cJSON.h>
#include <fcntl.h>
#include <pthread.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/klog.h>
#include <sys/stat.h>
#include <unistd.h>

enum { TAIL_BYTES=65536, EVENT_LIMIT=40 };
static const char *const families[]={
    "BROWSER_", "YOUTUBE_", "UI_", "WEB_", "WIFI_", "CELL_", "CAM_", "MIC_", "BT_", "U27_"
};
static const char *const numeric_fields[]={
    "errno","pid","exit","signal","expected","protocol_failed","monotonic_ms","elapsed_ms",
    "elapsed_us","attempt","state","generation","safe","failed","confirmed","status","code",
    "phase_code","reason_code","method_code","transport_code","count","width","height","bytes",
    "frames","drops","decode_drops","bridge_drops","interval_ms","send_ms","decode_ms",
    "memory","available","mounted","oom","tainted","ready","buffer","dropped","time","result",
    "position_ms","duration_ms","loaded_permille","gap_ms","stage_code"
};
static bool number(const char *text,size_t size)
{
    size_t i=text[0]=='-'?1u:0u;
    size_t digits=strspn(text+i,"0123456789");
    if(!digits || digits>14) return false;
    i+=digits;
    if(i==size) return true;
    if(i>=size || text[i++]!='.') return false;
    digits=strspn(text+i,"0123456789");
    return digits>0 && digits<=6 && i+digits==size;
}
bool support_report_event(const char *line,char result[201])
{
    size_t key_len=strcspn(line," \t\r\n");
    if(key_len>64 || strspn(line,"ABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789_")!=key_len) return false;
    bool accepted=false;
    for(size_t i=0;i<sizeof(families)/sizeof(*families);++i) {
        size_t prefix=strlen(families[i]);
        if(key_len>prefix && !strncmp(line,families[i],prefix) && line[key_len-1]!='_')
            accepted=true;
    }
    if(!accepted) return false;
    for(size_t i=1;i<key_len;++i) if(line[i]=='_' && line[i-1]=='_') return false;
    memcpy(result,line,key_len);
    size_t used=key_len;
    unsigned fields=0;
    for(const char *token=line+key_len;*token && fields<12;) {
        token+=strspn(token," \t\r\n");
        size_t length=strcspn(token," \t\r\n");
        if(!length) break;
        const char *equal=memchr(token,'=',length);
        if(equal && equal+1<token+length && number(equal+1,length-(size_t)(equal+1-token))) {
            for(size_t i=0;i<sizeof(numeric_fields)/sizeof(*numeric_fields);++i) {
                size_t size=strlen(numeric_fields[i]);
                if(size==(size_t)(equal-token) && !memcmp(token,numeric_fields[i],size) && used+length<200) {
                    result[used++]=' ';
                    memcpy(result+used,token,length);
                    used+=length;
                    ++fields;
                    break;
                }
            }
        }
        token+=length;
    }
    result[used]='\0';
    return true;
}

static pthread_mutex_t youtube_mutex=PTHREAD_MUTEX_INITIALIZER;
static const char *const youtube_samples[]={
    "YOUTUBE_MEDIA ", "YOUTUBE_FRAMES ", "YOUTUBE_IFRAME_ERROR ",
    "YOUTUBE_PCM_FIRST ", "YOUTUBE_PCM_GAP "
};
static char youtube_latest[sizeof(youtube_samples)/sizeof(*youtube_samples)][201];
static char youtube_timeline[16][201];
static unsigned youtube_next;

void support_report_remember(const char *format,...)
{
    char line[201],event[201];
    va_list args;
    va_start(args,format);
    int size=vsnprintf(line,sizeof(line),format,args);
    va_end(args);
    if(size<0 || size>=(int)sizeof(line) || strncmp(line,"YOUTUBE_",8) ||
       !support_report_event(line,event)) return;
    pthread_mutex_lock(&youtube_mutex);
    size_t i=0;
    while(i<sizeof(youtube_samples)/sizeof(*youtube_samples) &&
          strncmp(line,youtube_samples[i],strlen(youtube_samples[i]))) ++i;
    if(i<sizeof(youtube_samples)/sizeof(*youtube_samples)) strcpy(youtube_latest[i],event);
    else {
        strcpy(youtube_timeline[youtube_next],event);
        youtube_next=(youtube_next+1)%16;
    }
    pthread_mutex_unlock(&youtube_mutex);
}

static void append_retained(cJSON *events,const char *event)
{
    if(!event[0]) return;
    if(cJSON_GetArraySize(events)>=EVENT_LIMIT) cJSON_DeleteItemFromArray(events,0);
    cJSON_AddItemToArray(events,cJSON_CreateString(event));
}

static void append_youtube(cJSON *events)
{
    pthread_mutex_lock(&youtube_mutex);
    for(unsigned i=0;i<16;++i) append_retained(events,youtube_timeline[(youtube_next+i)%16]);
    for(size_t i=0;i<sizeof(youtube_latest)/sizeof(*youtube_latest);++i)
        append_retained(events,youtube_latest[i]);
    pthread_mutex_unlock(&youtube_mutex);
}

static cJSON *file_events(const char *path)
{
    cJSON *events=cJSON_CreateArray();
    int fd=open(path,O_RDONLY|O_CLOEXEC|O_NOFOLLOW|O_NONBLOCK);
    if(fd<0) return events;
    struct stat status;
    char *tail=malloc(TAIL_BYTES+1u);
    ssize_t size=-1;
    off_t offset=0;
    if(tail && !fstat(fd,&status) && S_ISREG(status.st_mode)) {
        offset=status.st_size>TAIL_BYTES?status.st_size-TAIL_BYTES:0;
        size=pread(fd,tail,TAIL_BYTES,offset);
    }
    close(fd);
    if(size>0) {
        tail[size]='\0';
        char *line=offset?strchr(tail,'\n'):tail;
        if(offset && line) ++line;
        for(char *end;line && (end=strchr(line,'\n'));line=end+1) {
            *end='\0';
            char event[201];
            if(!support_report_event(line,event)) continue;
            if(cJSON_GetArraySize(events)>=EVENT_LIMIT) cJSON_DeleteItemFromArray(events,0);
            cJSON_AddItemToArray(events,cJSON_CreateString(event));
        }
    }
    free(tail);
    return events;
}

static cJSON *kernel_events(void)
{
    cJSON *events=cJSON_CreateArray();
    char *tail=malloc(TAIL_BYTES+1u);
    if(!tail) return events;
    int size=klogctl(3,tail,TAIL_BYTES);
    if(size>=0) {
        tail[size]='\0';
        unsigned oom=0,mmc=0,wifi=0,fault=0;
        for(char *line=tail,*end;line && *line;line=end?end+1:NULL) {
            end=strchr(line,'\n');
            if(end) *end='\0';
            if(strstr(line,"Out of memory:") || strstr(line,"oom-kill:")) ++oom;
            if(strstr(line,"mmc") && strstr(line,"error")) ++mmc;
            if(strstr(line,"wl18") && (strstr(line,"error") || strstr(line,"fail"))) ++wifi;
            if(strstr(line,"Oops:") || strstr(line,"Kernel panic")) ++fault;
        }
        char summary[96];
        snprintf(summary,sizeof(summary),"KERNEL_SUMMARY available=1 oom=%u mmc=%u wifi=%u fault=%u",oom,mmc,wifi,fault);
        cJSON_AddItemToArray(events,cJSON_CreateString(summary));
    } else cJSON_AddItemToArray(events,cJSON_CreateString("KERNEL_SUMMARY available=0"));
    free(tail);
    return events;
}

static void browser_runtime_state(cJSON *events)
{
    FILE *mounts=fopen("/proc/self/mountinfo","r");
    bool mounted=false;
    if(mounts) {
        char line[1024];
        while(fgets(line,sizeof(line),mounts)) {
            if(strstr(line," /opt/radio4g-browser ")) {
                mounted=true;
                break;
            }
        }
        fclose(mounts);
    }
    char state[80];
    snprintf(state,sizeof(state),"BROWSER_RUNTIME_STATE available=%d mounted=%d",
        access("/opt/radio4g-browser/opt/chromium/chrome",X_OK)==0,mounted);
    if(cJSON_GetArraySize(events)>=EVENT_LIMIT) cJSON_DeleteItemFromArray(events,0);
    cJSON_AddItemToArray(events,cJSON_CreateString(state));
}

char *support_report_collect(const char *request)
{
    static const char *const keys[]={"ui","previous_ui","browser_runtime","bluetooth"};
    static const char *const paths[]={"/run/radio4g-ui.log","/run/radio4g-ui.previous.log",
        "/run/radio4g-browser-runtime.log","/run/radio4g-bluetooth-start.log"};
    cJSON *body=cJSON_CreateObject();
    cJSON *report=cJSON_AddObjectToObject(body,"report");
    cJSON *sources=cJSON_AddObjectToObject(report,"sources");
    if(!sources || !cJSON_AddStringToObject(body,"request",request) ||
       !cJSON_AddStringToObject(report,"app",RADIO_CONNECTED_VERSION)) {
        cJSON_Delete(body);
        return NULL;
    }
    for(size_t i=0;i<sizeof(keys)/sizeof(*keys);++i) {
        cJSON *events=file_events(paths[i]);
        if(!i) append_youtube(events);
        if(!strcmp(keys[i],"browser_runtime")) browser_runtime_state(events);
        cJSON_AddItemToObject(sources,keys[i],events);
    }
    cJSON_AddItemToObject(sources,"kernel",kernel_events());
    char *json=cJSON_PrintUnformatted(body);
    cJSON_Delete(body);
    return json;
}
