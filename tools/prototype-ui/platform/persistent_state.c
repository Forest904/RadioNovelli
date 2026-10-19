#define _GNU_SOURCE
#include "platform/persistent_state.h"
#include "device_identity.h"
#include <errno.h>
#include <fcntl.h>
#include <linux/limits.h>
#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/file.h>
#include <sys/mount.h>
#include <sys/stat.h>
#include <time.h>
#include <unistd.h>

#define DATA_DIR "/persist/radio4g-data/v1"
static int commit_lock=-1;
static pthread_mutex_t commit_mutex=PTHREAD_MUTEX_INITIALIZER;
static pthread_mutex_t media_mutex=PTHREAD_MUTEX_INITIALIZER;
static int media_lock=-1;
static bool file_equals(const char *path,const char *expected)
{
    char value[128]; FILE *f=fopen(path,"r");
    if(!f) return false;
    bool good=fgets(value,sizeof(value),f)!=NULL;
    fclose(f);
    if(!good) return false;
    value[strcspn(value,"\r\n")]=0;
    return good && !strcmp(value,expected);
}
static uint32_t checksum(const unsigned char *bytes,size_t size)
{
    uint32_t value=2166136261u;
    for(size_t i=0;i<size;++i) { value^=bytes[i]; value*=16777619u; }
    return value;
}
static void put32(unsigned char *p,uint32_t value)
{ for(unsigned i=0;i<4;++i) p[i]=(unsigned char)(value>>(8*i)); }
static uint32_t get32(const unsigned char *p)
{ return (uint32_t)p[0]|(uint32_t)p[1]<<8|(uint32_t)p[2]<<16|(uint32_t)p[3]<<24; }
static bool directory_ok(const char *directory,bool create)
{
    struct stat st;
    if(create && mkdir(directory,0700) && errno!=EEXIST) return false;
    return !lstat(directory,&st) && S_ISDIR(st.st_mode) && st.st_uid==geteuid() &&
        !(st.st_mode&077);
}
static bool read_record(const char *directory,const char *name,unsigned char *body,size_t size)
{
    if(!directory_ok(directory,false)) return false;
    int dir=open(directory,O_RDONLY|O_DIRECTORY|O_NOFOLLOW|O_CLOEXEC);
    if(dir<0) return false;
    int fd=openat(dir,name,O_RDONLY|O_NOFOLLOW|O_CLOEXEC);
    struct stat st; unsigned char header[16],extra;
    bool good=fd>=0 && !fstat(fd,&st) && S_ISREG(st.st_mode) && st.st_uid==geteuid() &&
        !(st.st_mode&077) && st.st_size==(off_t)(sizeof(header)+size) &&
        read(fd,header,sizeof(header))==(ssize_t)sizeof(header) &&
        !memcmp(header,"R4G27V1\0",8) && get32(header+8)==size &&
        read(fd,body,size)==(ssize_t)size && read(fd,&extra,1)==0 &&
        get32(header+12)==checksum(body,size);
    if(fd>=0) close(fd);
    close(dir); return good;
}
static bool write_record(const char *directory,const char *name,const unsigned char *body,size_t size,bool backup_old)
{
    if(!directory_ok(directory,true)) return false;
    int dir=open(directory,O_RDONLY|O_DIRECTORY|O_NOFOLLOW|O_CLOEXEC);
    if(dir<0) return false;
    unsigned char previous[sizeof(radio_wifi_secret_t)];
    struct stat old;
    bool existed=fstatat(dir,name,&old,AT_SYMLINK_NOFOLLOW)==0;
    if(existed && (old.st_size!=(off_t)(16+size) ||
       !read_record(directory,name,previous,size))) { close(dir); return false; }
    char temp[48]; snprintf(temp,sizeof(temp),".%s.%ld.tmp",name,(long)getpid());
    int fd=openat(dir,temp,O_WRONLY|O_CREAT|O_EXCL|O_NOFOLLOW|O_CLOEXEC,0600);
    unsigned char header[16]={0}; memcpy(header,"R4G27V1\0",8);
    put32(header+8,(uint32_t)size); put32(header+12,checksum(body,size));
    bool good=fd>=0 && fchmod(fd,0600)==0 &&
        write(fd,header,sizeof(header))==(ssize_t)sizeof(header) &&
        write(fd,body,size)==(ssize_t)size && fsync(fd)==0;
    if(fd>=0 && close(fd)) good=false;
    if(good && existed && backup_old) {
        char backup[48],backup_temp[48];
        snprintf(backup,sizeof(backup),"%s.previous",name);
        snprintf(backup_temp,sizeof(backup_temp),".%s.previous.tmp",name);
        unlinkat(dir,backup_temp,0);
        good=linkat(dir,name,dir,backup_temp,0)==0 &&
            renameat(dir,backup_temp,dir,backup)==0 && fsync(dir)==0;
        if(!good) unlinkat(dir,backup_temp,0);
    }
    if(good) good=renameat(dir,temp,dir,name)==0 && fsync(dir)==0;
    if(!good) unlinkat(dir,temp,0);
    close(dir); return good;
}
void radio_preferences_default(radio_preferences_t *v)
{ *v=(radio_preferences_t){.volume=33,.brightness=80,.timeout_seconds=60,.timezone=0}; }
static bool preferences_valid(const radio_preferences_t *v)
{
    return v->volume<=100 && (v->brightness==0 || (v->brightness>=80 && v->brightness<=100 && v->brightness%10==0)) &&
        (v->timeout_seconds==30 || v->timeout_seconds==60 || v->timeout_seconds==120 || v->timeout_seconds==300) &&
        v->timezone<=1 && (!v->last_fm_khz || (v->last_fm_khz>=87500 && v->last_fm_khz<=108000)) &&
        v->page<=4 && v->radio_tab<=3 && v->music_tab<=4 && v->focus_fm<=100;
}
bool radio_preferences_load(const char *directory,radio_preferences_t *v)
{
    unsigned char data[36];
    static const char *names[]={"preferences.v1","preferences.v1.previous"};
    for(unsigned generation=0;generation<2;++generation) {
        if(!read_record(directory,names[generation],data,sizeof(data))) continue;
        radio_preferences_t copy={0}; unsigned *fields[]={&copy.volume,&copy.brightness,&copy.timeout_seconds,
            &copy.timezone,&copy.last_fm_khz,&copy.page,&copy.radio_tab,&copy.music_tab,&copy.focus_fm};
        for(unsigned i=0;i<9;++i) *fields[i]=get32(data+i*4);
        if(preferences_valid(&copy)) { *v=copy; return true; }
    }
    return false;
}
bool radio_preferences_save(const char *directory,const radio_preferences_t *v)
{
    if(!preferences_valid(v)) return false;
    unsigned char data[36]; const unsigned fields[]={v->volume,v->brightness,v->timeout_seconds,
        v->timezone,v->last_fm_khz,v->page,v->radio_tab,v->music_tab,v->focus_fm};
    for(unsigned i=0;i<9;++i) put32(data+i*4,fields[i]);
    return write_record(directory,"preferences.v1",data,sizeof(data),true);
}
static bool network_valid(const radio_wifi_network_t *v)
{
    size_t n=strnlen(v->ssid_hex,sizeof(v->ssid_hex)),p=strnlen(v->password,sizeof(v->password));
    if(n<2 || n>64 || n%2 || p<8 || p>63) return false;
    for(size_t i=0;i<n;++i) if(!((v->ssid_hex[i]>='0' && v->ssid_hex[i]<='9') ||
        (v->ssid_hex[i]>='a' && v->ssid_hex[i]<='f'))) return false;
    for(size_t i=0;i<p;++i) if((unsigned char)v->password[i]<32 || (unsigned char)v->password[i]>126) return false;
    return true;
}
static bool secret_valid(const radio_wifi_secret_t *v)
{
    if(v->count>8 || (v->count && v->preferred>=v->count)) return false;
    for(uint32_t i=0;i<v->count;++i) {
        if(!network_valid(&v->networks[i])) return false;
        for(uint32_t j=0;j<i;++j) if(!strcmp(v->networks[i].ssid_hex,v->networks[j].ssid_hex)) return false;
    }
    return true;
}
bool radio_wifi_secret_load(const char *directory,radio_wifi_secret_t *v)
{
    radio_wifi_secret_t copy={0};
    /* A forgotten network must never reappear from a stale backup. */
    if(!read_record(directory,"wifi.v1",(unsigned char *)&copy,sizeof(copy))) return false;
    if(!secret_valid(&copy)) return false;
    *v=copy; return true;
}
bool radio_wifi_secret_save(const char *directory,const radio_wifi_secret_t *v)
{
    return secret_valid(v) && write_record(directory,"wifi.v1",(const unsigned char *)v,sizeof(*v),false);
}
bool radio_wifi_secret_put(radio_wifi_secret_t *v,const char *hex,const char *password)
{
    radio_wifi_network_t network={0};
    if(strlen(hex)>=sizeof(network.ssid_hex) || strlen(password)>=sizeof(network.password)) return false;
    snprintf(network.ssid_hex,sizeof(network.ssid_hex),"%s",hex);
    snprintf(network.password,sizeof(network.password),"%s",password);
    if(!network_valid(&network) || !secret_valid(v)) return false;
    uint32_t i=0;
    while(i<v->count && strcmp(v->networks[i].ssid_hex,hex)) ++i;
    if(i==v->count) {
        if(v->count==8) return false;
        ++v->count;
    }
    v->networks[i]=network; v->preferred=i; return true;
}
bool radio_wifi_secret_remove(radio_wifi_secret_t *v,const char *hex)
{
    if(!secret_valid(v)) return false;
    uint32_t i=0; while(i<v->count && strcmp(v->networks[i].ssid_hex,hex)) ++i;
    if(i==v->count) return false;
    for(uint32_t j=i+1;j<v->count;++j) v->networks[j-1]=v->networks[j];
    --v->count; memset(&v->networks[v->count],0,sizeof(v->networks[0]));
    v->preferred=v->count?0:0; return true;
}
bool radio_wifi_secret_forget(const char *directory)
{
    radio_wifi_secret_t empty={0};
    return radio_wifi_secret_save(directory,&empty);
}
bool radio_persist_begin(void)
{
    if(pthread_mutex_lock(&commit_mutex)) return false;
    if(commit_lock>=0) { pthread_mutex_unlock(&commit_mutex); return false; }
    int fd=open("/run/radio4g-data.lock",O_RDWR|O_CREAT|O_CLOEXEC|O_NOFOLLOW,0600);
    if(fd<0 || flock(fd,LOCK_EX)) { if(fd>=0) close(fd); pthread_mutex_unlock(&commit_mutex); return false; }
    char source[80],mountpoint[80],kind[20],options[160];
    FILE *f=fopen("/proc/mounts","r"); bool found=false;
    if(!f) { flock(fd,LOCK_UN); close(fd); pthread_mutex_unlock(&commit_mutex); return false; }
    while(fscanf(f,"%79s %79s %19s %159s %*d %*d",source,mountpoint,kind,options)==4)
        if(!strcmp(mountpoint,"/persist")) { found=!strcmp(source,"/dev/mmcblk2p10") && !strcmp(kind,"ext4") &&
            !strncmp(options,"ro,",3); break; }
    fclose(f);
    if(!found || !file_equals("/sys/class/block/mmcblk2/device/cid",RADIO_DEVICE_CID) ||
       !file_equals("/sys/class/block/mmcblk2p10/start",RADIO_P10_START) ||
       !file_equals("/sys/class/block/mmcblk2p10/size",RADIO_P10_SECTORS) ||
       !file_equals("/persist/radio4g-layout",RADIO_LAYOUT_MARKER) ||
       mount(NULL,"/persist",NULL,MS_REMOUNT|MS_NOSUID|MS_NODEV,NULL)) {
        flock(fd,LOCK_UN); close(fd); pthread_mutex_unlock(&commit_mutex); return false;
    }
    commit_lock=fd;
    if(mkdir("/persist/radio4g-data",0700) && errno!=EEXIST) { radio_persist_end(); return false; }
    return true;
}
bool radio_persist_end(void)
{
    sync();
    bool good=mount(NULL,"/persist",NULL,MS_REMOUNT|MS_RDONLY|MS_NOSUID|MS_NODEV,NULL)==0;
    if(commit_lock>=0) { flock(commit_lock,LOCK_UN); close(commit_lock); commit_lock=-1; }
    pthread_mutex_unlock(&commit_mutex);
    return good;
}
static bool media_failure(const char *check,int error)
{
    struct timespec t; clock_gettime(CLOCK_MONOTONIC,&t);
    fprintf(stderr,"MEDIA_ERROR mono_s=%lld check=%s errno=%d\n",(long long)t.tv_sec,check,error);
    errno=error; return false;
}
static bool media_identity(bool readonly)
{
    if(!file_equals("/sys/class/block/mmcblk2/device/cid",RADIO_DEVICE_CID)) return media_failure("cid",ENODEV);
    if(!file_equals("/sys/class/block/mmcblk2p4/start",RADIO_P4_START) ||
       !file_equals("/sys/class/block/mmcblk2p4/size",RADIO_P4_SECTORS)) return media_failure("geometry",ENODEV);
    static const unsigned char uuid[16]={RADIO_MEDIA_UUID_BYTES};
    unsigned char observed[16],state[2]; int block=open("/dev/mmcblk2p4",O_RDONLY|O_CLOEXEC|O_NOFOLLOW);
    if(block<0) return media_failure("block-open",errno);
    const char *failed=NULL; int failure=ENODEV;
    if(pread(block,observed,sizeof(observed),1024+104)!=(ssize_t)sizeof(observed)) { failed="uuid-read"; failure=EIO; }
    else if(memcmp(observed,uuid,sizeof(uuid))) failed="uuid";
    else if(readonly) {
        if(pread(block,state,sizeof(state),1024+58)!=(ssize_t)sizeof(state)) { failed="state-read"; failure=EIO; }
        else if(state[0]!=1 || state[1]!=0) { failed="filesystem-dirty"; failure=EUCLEAN; }
    }
    close(block);
    if(failed) return media_failure(failed,failure);
    FILE *f=fopen("/proc/mounts","r");
    if(!f) return media_failure("mounts-open",errno);
    char source[80],mountpoint[80],kind[20],options[160]; bool found=false;
    while(fscanf(f,"%79s %79s %19s %159s %*d %*d",source,mountpoint,kind,options)==4) {
        if(strcmp(mountpoint,"/data")) continue;
        found=!strcmp(source,"/dev/mmcblk2p4") && !strcmp(kind,"ext4") &&
            !strncmp(options,readonly?"ro,":"rw,",3) && strstr(options,"nosuid") && strstr(options,"nodev");
        break;
    }
    fclose(f); return found || media_failure(readonly?"mount-readonly":"mount-writable",ENODEV);
}
bool radio_media_ready(void) { return media_identity(true); }
bool radio_media_begin(void)
{
    if(pthread_mutex_lock(&media_mutex)) return false;
    int fd=open("/run/radio4g-media.lock",O_RDWR|O_CREAT|O_CLOEXEC|O_NOFOLLOW,0600);
    if(fd<0 || flock(fd,LOCK_EX) || !media_identity(true) ||
       mount(NULL,"/data",NULL,MS_REMOUNT|MS_NOSUID|MS_NODEV|MS_NOEXEC,NULL)) {
        int failure=errno;
        if(fd>=0) { flock(fd,LOCK_UN); close(fd); }
        pthread_mutex_unlock(&media_mutex); return media_failure("transaction-begin",failure);
    }
    media_lock=fd;
    if(!media_identity(false)) { radio_media_end(); return false; }
    return true;
}
bool radio_media_end(void)
{
    sync();
    bool good=mount(NULL,"/data",NULL,MS_REMOUNT|MS_RDONLY|MS_NOSUID|MS_NODEV|MS_NOEXEC,NULL)==0 &&
        media_identity(true);
    int failure=errno;
    if(media_lock>=0) { flock(media_lock,LOCK_UN); close(media_lock); media_lock=-1; }
    pthread_mutex_unlock(&media_mutex);
    return good || media_failure("transaction-end",failure);
}
