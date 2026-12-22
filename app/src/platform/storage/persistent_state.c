#define _GNU_SOURCE
#include "src/platform/storage/persistent_state.h"
#include "src/platform/storage/persist_file.h"
#include "src/platform/storage/persist_lock.h"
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
