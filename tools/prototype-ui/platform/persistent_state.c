#define _GNU_SOURCE
#include "platform/persistent_state.h"
#include "platform/persist_file.h"
#include "platform/eq_v1.h"
#include "platform/persist_lock.h"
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
#include <sys/statvfs.h>
#include <time.h>
#include <unistd.h>

#define DATA_DIR "/persist/radio4g-data/v1"
static int commit_lock=-1;
static _Thread_local persist_result_t commit_thread_result;
static bool commit_uncertain=false;
static bool commit_published=false;
static bool commit_aborted=false;
static pthread_mutex_t commit_mutex=PTHREAD_MUTEX_INITIALIZER;
static pthread_mutex_t media_mutex=PTHREAD_MUTEX_INITIALIZER;
static int media_lock=-1;
static bool media_uncertain=false;
static bool media_commit_uncertain=false;
static bool media_published=false;
static _Thread_local persist_result_t media_result;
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
static bool p10_uuid_ok(void)
{
    static const unsigned char expected[16]={0x0d,0x52,0xe7,0x3e,0xcf,0x1f,0x43,0xd0,
        0xa5,0x74,0xae,0x29,0xaa,0xb6,0xfb,0x90};
    unsigned char actual[16];
    int fd=open("/dev/mmcblk2p10",O_RDONLY|O_CLOEXEC|O_NOFOLLOW);
    bool good=fd>=0 && pread(fd,actual,sizeof(actual),1024+104)==(ssize_t)sizeof(actual) &&
        !memcmp(actual,expected,sizeof(actual));
    if(fd>=0) close(fd);
    return good;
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
persist_read_status_t persist_record_read(const char *directory,const char *name,unsigned char *body,size_t size)
{
    if(!directory_ok(directory,false)) {
        struct stat check;
        return lstat(directory,&check) && errno==ENOENT?PERSIST_READ_MISSING:PERSIST_READ_IO;
    }
    int dir=open(directory,O_RDONLY|O_DIRECTORY|O_NOFOLLOW|O_CLOEXEC);
    if(dir<0) return PERSIST_READ_IO;
    int fd=openat(dir,name,O_RDONLY|O_NONBLOCK|O_NOFOLLOW|O_CLOEXEC);
    int open_error=errno;
    if(fd<0) { close(dir); return open_error==ENOENT?PERSIST_READ_MISSING:PERSIST_READ_IO; }
    struct stat st; unsigned char header[16],extra;
    persist_read_status_t result=PERSIST_READ_CORRUPT;
    if(fstat(fd,&st)) result=PERSIST_READ_IO;
    else if(!S_ISREG(st.st_mode) || st.st_uid!=geteuid() || (st.st_mode&077)) result=PERSIST_READ_FOREIGN;
    else if(st.st_size>=8 && persist_read_all(fd,header,8)) {
        if(memcmp(header,"R4G27V1\0",8))
            result=!memcmp(header,"R4G27V",6)?PERSIST_READ_FUTURE:PERSIST_READ_CORRUPT;
        else if(st.st_size==(off_t)(sizeof(header)+size) &&
                persist_read_all(fd,header+8,8) && get32(header+8)==size &&
                persist_read_all(fd,body,size) && read(fd,&extra,1)==0 &&
                get32(header+12)==checksum(body,size)) result=PERSIST_READ_VALID;
    }
    close(fd);
    close(dir); return result;
}
static persist_record_result_t write_record(const char *directory,const char *name,const unsigned char *body,size_t size,bool backup_old)
{
    if(!directory_ok(directory,true)) return PERSIST_RECORD_ABORTED;
    int dir=open(directory,O_RDONLY|O_DIRECTORY|O_NOFOLLOW|O_CLOEXEC);
    if(dir<0) return PERSIST_RECORD_ABORTED;
    struct stat old;
    bool existed=fstatat(dir,name,&old,AT_SYMLINK_NOFOLLOW)==0;
    if(existed) {
        unsigned char *previous=malloc(size);
        bool valid=previous && old.st_size==(off_t)(16+size) &&
            persist_record_read(directory,name,previous,size)==PERSIST_READ_VALID;
        free(previous);
        if(!valid) { close(dir); return PERSIST_RECORD_ABORTED; }
    }
    char temp[48]; snprintf(temp,sizeof(temp),".%s.%ld.tmp",name,(long)getpid());
    int fd=openat(dir,temp,O_WRONLY|O_CREAT|O_EXCL|O_NOFOLLOW|O_CLOEXEC,0600);
    unsigned char header[16]={0}; memcpy(header,"R4G27V1\0",8);
    put32(header+8,(uint32_t)size); put32(header+12,checksum(body,size));
    bool good=fd>=0 && fchmod(fd,0600)==0 &&
        persist_write_all(fd,header,sizeof(header)) &&
        persist_write_all(fd,body,size) && fsync(fd)==0;
    if(fd>=0 && close(fd)) good=false;
    bool uncertain=false;
    if(good && existed && backup_old) {
        char backup[48],backup_temp[48];
        snprintf(backup,sizeof(backup),"%s.previous",name);
        snprintf(backup_temp,sizeof(backup_temp),".%s.previous.tmp",name);
        unlinkat(dir,backup_temp,0);
        bool backed_up=linkat(dir,name,dir,backup_temp,0)==0 &&
            renameat(dir,backup_temp,dir,backup)==0;
        good=backed_up && fsync(dir)==0;
        uncertain=backed_up && !good;
        if(!good) unlinkat(dir,backup_temp,0);
    }
    if(good) {
        bool published=renameat(dir,temp,dir,name)==0;
        good=published && fsync(dir)==0;
        uncertain=published && !good;
    }
    /* An incomplete write or uncertain publish is evidence for explicit
     * recovery. A later writer cannot silently reuse this transaction name. */
    close(dir);
    return good?PERSIST_RECORD_SAVED:uncertain?PERSIST_RECORD_UNCERTAIN:PERSIST_RECORD_ABORTED;
}

bool persist_record_write(const char *directory,const char *name,const unsigned char *body,size_t size,bool backup_old)
{
    return write_record(directory,name,body,size,backup_old)==PERSIST_RECORD_SAVED;
}
void radio_preferences_default(radio_preferences_t *v)
{ *v=(radio_preferences_t){.volume=33,.brightness=80,.timeout_seconds=60,.timezone=0}; }
static bool decode_eq(eq_preferences_t *eq)
{
    if(eq->route>3) return false;
    for(unsigned i=0;i<EQ_OUTPUT_COUNT;++i)
        for(unsigned j=0;j<EQ_BANDS;++j)
            if(!eq_v1_decode(eq->curve[i].db[j],&eq->curve[i].db[j])) return false;
    return true;
}
_Static_assert(sizeof(eq_preferences_t)==16,"fixed width equalizer record");
static bool preferences_valid(const radio_preferences_t *v)
{
    return v->volume<=100 && (v->brightness==0 || (v->brightness>=80 && v->brightness<=100 && v->brightness%10==0)) &&
        (v->timeout_seconds==30 || v->timeout_seconds==60 || v->timeout_seconds==120 || v->timeout_seconds==300) &&
        v->timezone<=1 && (!v->last_fm_khz || (v->last_fm_khz>=87500 && v->last_fm_khz<=108000)) &&
        v->page<=4 && v->radio_tab<=3 && v->music_tab<=4 && v->focus_fm<=100;
}
persist_read_status_t radio_preferences_load_status(const char *directory,radio_preferences_t *v)
{
    unsigned char data[36];
    static const char *names[]={"preferences.v1","preferences.v1.previous"};
    persist_read_status_t primary=PERSIST_READ_MISSING;
    for(unsigned generation=0;generation<2;++generation) {
        persist_read_status_t status=persist_record_read(directory,names[generation],data,sizeof(data));
        if(!generation) primary=status;
        if(status==PERSIST_READ_FUTURE || status==PERSIST_READ_FOREIGN || status==PERSIST_READ_IO)
            return status;
        if(status!=PERSIST_READ_VALID) continue;
        radio_preferences_t copy={0}; unsigned *fields[]={&copy.volume,&copy.brightness,&copy.timeout_seconds,
            &copy.timezone,&copy.last_fm_khz,&copy.page,&copy.radio_tab,&copy.music_tab,&copy.focus_fm};
        for(unsigned i=0;i<9;++i) *fields[i]=get32(data+i*4);
        if(preferences_valid(&copy)) {
            eq_preferences_t eq={0};
            persist_read_status_t eq_status=persist_record_read(directory,"equalizer.v1",(unsigned char *)&eq,sizeof(eq));
            if(eq_status==PERSIST_READ_VALID && decode_eq(&eq)) copy.eq=eq;
            else if(eq_status==PERSIST_READ_CORRUPT || eq_status==PERSIST_READ_VALID) {
                if(persist_record_read(directory,"equalizer.v1.previous",(unsigned char *)&eq,sizeof(eq))==PERSIST_READ_VALID &&
                   decode_eq(&eq)) copy.eq=eq;
            }
            *v=copy;
            return generation?PERSIST_READ_PREVIOUS:PERSIST_READ_VALID;
        }
        if(!generation) primary=PERSIST_READ_CORRUPT;
    }
    return primary;
}
bool radio_preferences_load(const char *directory,radio_preferences_t *v)
{
    persist_read_status_t result=radio_preferences_load_status(directory,v);
    return result==PERSIST_READ_VALID || result==PERSIST_READ_PREVIOUS;
}
persist_record_result_t radio_preferences_save_main(const char *directory,const radio_preferences_t *v)
{
    if(!preferences_valid(v)) return PERSIST_RECORD_ABORTED;
    unsigned char data[36]; const unsigned fields[]={v->volume,v->brightness,v->timeout_seconds,
        v->timezone,v->last_fm_khz,v->page,v->radio_tab,v->music_tab,v->focus_fm};
    for(unsigned i=0;i<9;++i) put32(data+i*4,fields[i]);
    return write_record(directory,"preferences.v1",data,sizeof(data),true);
}
persist_record_result_t radio_preferences_save_eq(const char *directory,const eq_preferences_t *eq)
{
    eq_preferences_t checked=*eq;
    if(!decode_eq(&checked) || memcmp(&checked,eq,sizeof(checked))) return PERSIST_RECORD_ABORTED;
    eq_preferences_t old={0};
    persist_read_status_t status=persist_record_read(directory,"equalizer.v1",(unsigned char *)&old,sizeof(old));
    checked=old;
    if(status!=PERSIST_READ_MISSING && (status!=PERSIST_READ_VALID || !decode_eq(&checked))) return PERSIST_RECORD_ABORTED;
    return !memcmp(&old,eq,sizeof(old))?PERSIST_RECORD_UNCHANGED:
        write_record(directory,"equalizer.v1",(const unsigned char *)eq,sizeof(*eq),true);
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
persist_read_status_t radio_wifi_secret_load_status(const char *directory,radio_wifi_secret_t *v)
{
    radio_wifi_secret_t copy={0};
    /* A forgotten network must never reappear from a stale backup. */
    persist_read_status_t status=persist_record_read(directory,"wifi.v1",(unsigned char *)&copy,sizeof(copy));
    if(status!=PERSIST_READ_VALID) return status;
    if(!secret_valid(&copy)) return PERSIST_READ_CORRUPT;
    *v=copy; return PERSIST_READ_VALID;
}
bool radio_wifi_secret_load(const char *directory,radio_wifi_secret_t *v)
{ return radio_wifi_secret_load_status(directory,v)==PERSIST_READ_VALID; }
bool radio_wifi_secret_save(const char *directory,const radio_wifi_secret_t *v)
{
    return secret_valid(v) && persist_record_write(directory,"wifi.v1",(const unsigned char *)v,sizeof(*v),false);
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
static bool sync_volume(const char *mountpoint)
{
    int fd=open(mountpoint,O_RDONLY|O_DIRECTORY|O_NOFOLLOW|O_CLOEXEC);
    if(fd<0) return false;
    bool synced=syncfs(fd)==0;
    close(fd);
    return synced;
}

static persist_result_t finish_result(bool synced,bool readonly,bool published,bool uncertain)
{
    return (persist_result_t){
        .phase=readonly?PERSIST_PHASE_READONLY:synced?PERSIST_PHASE_SYNCED:
            published?PERSIST_PHASE_PUBLISHED:PERSIST_PHASE_WRITABLE,
        .error=!readonly?PERSIST_ERROR_READONLY:!synced?PERSIST_ERROR_SYNC:
            uncertain?PERSIST_ERROR_IO:PERSIST_ERROR_NONE,
        .commit_confirmed=published && synced && readonly && !uncertain,
        .release_confirmed=readonly
    };
}

bool radio_persist_begin(void)
{
    commit_thread_result=(persist_result_t){.error=PERSIST_ERROR_LOCK};
    if(!persist_lock_wait_mutex(&commit_mutex)) return false;
    if(commit_uncertain) {
        commit_thread_result.error=PERSIST_ERROR_IO;
        pthread_mutex_unlock(&commit_mutex);
        return false;
    }
    if(commit_lock>=0) { pthread_mutex_unlock(&commit_mutex); return false; }
    int fd=open("/run/radio4g-data.lock",O_RDWR|O_CREAT|O_CLOEXEC|O_NOFOLLOW,0600);
    if(fd<0 || !persist_lock_wait_file(fd)) { if(fd>=0) close(fd); pthread_mutex_unlock(&commit_mutex); return false; }
    commit_thread_result.error=PERSIST_ERROR_IDENTITY;
    char source[80],mountpoint[80],kind[20],options[160];
    FILE *f=fopen("/proc/mounts","r"); bool found=false;
    if(!f) { flock(fd,LOCK_UN); close(fd); pthread_mutex_unlock(&commit_mutex); return false; }
    while(fscanf(f,"%79s %79s %19s %159s %*d %*d",source,mountpoint,kind,options)==4)
        if(!strcmp(mountpoint,"/persist")) { found=!strcmp(source,"/dev/mmcblk2p10") && !strcmp(kind,"ext4") &&
            !strncmp(options,"ro,",3); break; }
    fclose(f);
    struct statvfs space;
    if(!found || !file_equals("/sys/class/block/mmcblk2/device/cid",RADIO_DEVICE_CID) ||
       !file_equals("/sys/class/block/mmcblk2p10/start",RADIO_P10_START) ||
       !file_equals("/sys/class/block/mmcblk2p10/size",RADIO_P10_SECTORS) ||
       !p10_uuid_ok() || !file_equals("/persist/radio4g-layout",RADIO_LAYOUT_MARKER)) goto refused;
    commit_thread_result.error=PERSIST_ERROR_IO;
    if(statvfs("/persist",&space)) goto refused;
    if((uint64_t)space.f_bavail*space.f_frsize<1048576u) {
        commit_thread_result.error=PERSIST_ERROR_SPACE;
        goto refused;
    }
    if(mount(NULL,"/persist",NULL,MS_REMOUNT|MS_NOSUID|MS_NODEV,NULL)) goto refused;
    commit_lock=fd;
    commit_thread_result=(persist_result_t){.phase=PERSIST_PHASE_WRITABLE};
    commit_published=false;
    commit_aborted=false;
    if(mkdir("/persist/radio4g-data",0700) && errno!=EEXIST) {
        radio_persist_end();
        if(commit_thread_result.error==PERSIST_ERROR_NONE) commit_thread_result.error=PERSIST_ERROR_IO;
        return false;
    }
    return true;
refused:
    close(fd);
    pthread_mutex_unlock(&commit_mutex);
    return false;
}
bool radio_persist_end(void)
{
    bool synced=sync_volume("/persist");
    bool good=mount(NULL,"/persist",NULL,MS_REMOUNT|MS_RDONLY|MS_NOSUID|MS_NODEV,NULL)==0;
    if(good) {
        char source[80],mountpoint[80],kind[20],options[160];
        FILE *f=fopen("/proc/mounts","r"); bool ro=false;
        if(f) {
            while(fscanf(f,"%79s %79s %19s %159s %*d %*d",source,mountpoint,kind,options)==4)
                if(!strcmp(mountpoint,"/persist")) {
                    ro=!strcmp(source,"/dev/mmcblk2p10") && !strcmp(kind,"ext4") && !strncmp(options,"ro,",3);
                    break;
                }
            fclose(f);
        }
        good=ro;
    }
    commit_thread_result=finish_result(synced,good,commit_published,commit_uncertain);
    if(commit_aborted && commit_thread_result.error==PERSIST_ERROR_NONE)
        commit_thread_result.error=PERSIST_ERROR_IO;
    if(!good || !synced) commit_uncertain=true;
    /* Keep the interprocess lock until process exit when RO/durability is
     * uncertain. A second process must not reopen the same volume for write. */
    if(commit_lock>=0 && !commit_uncertain) {
        flock(commit_lock,LOCK_UN); close(commit_lock); commit_lock=-1;
    }
    pthread_mutex_unlock(&commit_mutex);
    return good && synced;
}
void radio_persist_published(bool published)
{
    if(commit_lock>=0 && published) commit_published=true;
    else if(commit_lock>=0) commit_uncertain=true;
}
void radio_persist_aborted(void)
{
    if(commit_lock>=0) commit_aborted=true;
}
persist_result_t radio_persist_last_result(void) { return commit_thread_result; }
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
int radio_media_read_begin(void)
{
    int fd=open("/run/radio4g-media.lock",O_RDWR|O_CREAT|O_CLOEXEC|O_NOFOLLOW,0600);
    if(fd>=0 && flock(fd,LOCK_SH|LOCK_NB)==0 && media_identity(true)) return fd;
    if(fd>=0) close(fd);
    return -1;
}
bool radio_media_begin(void)
{
    media_result=(persist_result_t){.error=PERSIST_ERROR_LOCK};
    if(pthread_mutex_trylock(&media_mutex)) return false;
    if(media_uncertain) {
        media_result.error=PERSIST_ERROR_IO;
        pthread_mutex_unlock(&media_mutex);
        return false;
    }
    int fd=open("/run/radio4g-media.lock",O_RDWR|O_CREAT|O_CLOEXEC|O_NOFOLLOW,0600);
    /* Readers take a short shared lease per record. A writer may wait for
     * that lease before opening its RW window, on the service worker only. */
    if(fd<0 || !persist_lock_wait_file(fd)) goto failed;
    /* A camera writer can exit after an uncertain commit. Keep the refusal
     * visible to other writers for the rest of this boot. */
    char marker;
    ssize_t marker_size=pread(fd,&marker,1,0);
    if(marker_size!=0) {
        media_result.error=PERSIST_ERROR_IO;
        if(marker_size>0) errno=EUCLEAN;
        goto failed;
    }
    media_result.error=PERSIST_ERROR_IDENTITY;
    if(!media_identity(true)) goto failed;
    media_result.error=PERSIST_ERROR_IO;
    if(pwrite(fd,"!",1,0)!=1) goto failed;
    if(mount(NULL,"/data",NULL,MS_REMOUNT|MS_NOSUID|MS_NODEV|MS_NOEXEC,NULL)) {
        int failure=errno;
        if(media_identity(true) && ftruncate(fd,0)) media_failure("clear-transaction",errno);
        errno=failure;
        goto failed;
    }
    media_lock=fd;
    media_commit_uncertain=false;
    media_published=false;
    media_result=(persist_result_t){.phase=PERSIST_PHASE_WRITABLE};
    if(!media_identity(false)) { radio_media_end(); return false; }
    return true;
failed:;
    int failure=errno;
    if(fd>=0) close(fd);
    pthread_mutex_unlock(&media_mutex);
    return media_failure("transaction-begin",failure);
}
void radio_media_published(bool confirmed)
{
    media_published=true;
    if(!confirmed) media_commit_uncertain=true;
}
bool radio_media_end(void)
{
    struct timespec start,finished;
    clock_gettime(CLOCK_MONOTONIC,&start);
    bool synced=sync_volume("/data");
    bool readonly=mount(NULL,"/data",NULL,MS_REMOUNT|MS_RDONLY|MS_NOSUID|MS_NODEV|MS_NOEXEC,NULL)==0 &&
        media_identity(true);
    media_result=finish_result(synced,readonly,media_published,media_commit_uncertain);
    if(media_result.error==PERSIST_ERROR_NONE && ftruncate(media_lock,0))
        media_result.error=PERSIST_ERROR_IO;
    media_uncertain=media_result.error!=PERSIST_ERROR_NONE;
    if(!media_uncertain) {
        close(media_lock);
        media_lock=-1;
    }
    clock_gettime(CLOCK_MONOTONIC,&finished);
    long long elapsed=(finished.tv_sec-start.tv_sec)*1000LL+
        (finished.tv_nsec-start.tv_nsec)/1000000LL;
    fprintf(stderr,"MEDIA_END elapsed_ms=%lld sync=%u ro=%u commit=%u error=%u\n",
        elapsed,synced,readonly,media_result.commit_confirmed,media_result.error);
    pthread_mutex_unlock(&media_mutex);
    return media_result.error==PERSIST_ERROR_NONE || media_failure("transaction-end",EIO);
}
persist_result_t radio_media_last_result(void) { return media_result; }
