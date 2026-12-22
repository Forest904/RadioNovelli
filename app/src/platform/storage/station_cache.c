#define _GNU_SOURCE
#include "src/platform/storage/station_cache.h"
#include "src/platform/storage/persist_file.h"
#include "src/platform/workers/thread_reap.h"
#include "src/platform/storage/persistent_state.h"
#include "src/core/player/fm_request.h"
#include "device_identity.h"
#include <mbedtls/sha256.h>
#include <errno.h>
#include <fcntl.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <sys/statvfs.h>
#include <unistd.h>

enum { HEADER=192, ENTRY=196, HASH_AT=160, VERSION=1 };
static const char *filename(station_kind_t kind)
{ return kind==STATION_FM?"fm-catalog.v1":kind==STATION_DAB?"dab-catalog.v1":NULL; }
static void put(unsigned char *p,uint64_t n,unsigned bytes)
{ for(unsigned i=0;i<bytes;i++) p[i]=(unsigned char)(n>>(i*8)); }
static uint64_t get(const unsigned char *p,unsigned bytes)
{ uint64_t n=0; for(unsigned i=0;i<bytes;i++) n|=(uint64_t)p[i]<<(i*8); return n; }
static bool digest(const void *p,size_t n,unsigned char hash[32])
{ return !mbedtls_sha256(p,n,hash,0); }
bool station_cache_dab_hash(const uint8_t info[8],unsigned char hash[32])
{
    /* Versioned, fixed-width vendor identity, MCU 0.0.8.10, no index/RF metric. */
    unsigned char canonical[24]="T4B-DAB-ID-v1";
    canonical[12]=0; canonical[13]=0; canonical[14]=8; canonical[15]=10;
    memcpy(canonical+16,info,8);
    return digest(canonical,sizeof(canonical),hash);
}
static void identity(unsigned char hash[32])
{
    static const char id[]=RADIO_DEVICE_CID "|0d52e73e-cf1f-43d0-a574-ae29aab6fb90|"
        RADIO_LAYOUT_MARKER "|" RADIO_P10_START "|" RADIO_P10_SECTORS "|"
        RADIO_P4_START "|" RADIO_P4_SECTORS;
    if(!digest(id,sizeof(id)-1,hash)) memset(hash,0,32);
}
static bool text_ok(const char *p,size_t capacity)
{
    size_t n=strnlen(p,capacity);
    if(n==capacity) return false;
    for(size_t i=0;i<n;i++) if((unsigned char)p[i]<32 || (unsigned char)p[i]==127) return false;
    return true;
}
static bool valid(const station_cache_t *s)
{
    if(!filename(s->kind) || !s->generation || s->count>(s->kind==STATION_FM?STATION_CACHE_MAX:STATION_CACHE_DAB_MAX) ||
       strnlen(s->boot_id,sizeof(s->boot_id))!=36 || !text_ok(s->boot_id,sizeof(s->boot_id))) return false;
    for(unsigned i=0;i<36;i++) {
        char c=s->boot_id[i];
        if(i==8 || i==13 || i==18 || i==23) { if(c!='-') return false; }
        else if(!((c>='0' && c<='9') || (c>='a' && c<='f'))) return false;
    }
    for(unsigned i=0;i<s->count;i++) {
        const station_entry_t *e=&s->entries[i];
        if(!text_ok(e->name,sizeof(e->name)) || !text_ok(e->ensemble,sizeof(e->ensemble))) return false;
        if(s->kind==STATION_FM) {
            if(!fm_frequency_valid(e->key) || (i && e->key<=s->entries[i-1].key)) return false;
        } else {
            unsigned char any=0;
            for(unsigned j=0;j<32;j++) any|=e->service_hash[j];
            if(e->key!=i || !e->name[0] || !any) return false;
        }
    }
    return true;
}
static int directory(const char *path)
{
    int fd=open(path,O_RDONLY|O_DIRECTORY|O_NOFOLLOW|O_CLOEXEC);
    struct stat st;
    if(fd>=0 && (fstat(fd,&st) || st.st_uid!=geteuid() || (st.st_mode&077))) { close(fd); errno=EPERM; return -1; }
    return fd;
}
static station_cache_status_t read_at(int dir,const char *name,station_kind_t kind,station_cache_t *out)
{
    /* Validate the file type without blocking on an unexpected FIFO/device. */
    int fd=openat(dir,name,O_RDONLY|O_NONBLOCK|O_NOFOLLOW|O_CLOEXEC);
    if(fd<0) return errno==ENOENT?CACHE_MISSING:CACHE_INVALID;
    struct stat st;
    if(fstat(fd,&st) || !S_ISREG(st.st_mode) || st.st_uid!=geteuid() || (st.st_mode&077) ||
       st.st_size<HEADER || st.st_size>HEADER+STATION_CACHE_MAX*ENTRY) { close(fd); return CACHE_INVALID; }
    size_t size=(size_t)st.st_size;
    unsigned char *data=malloc(size), hash[32], expected[32];
    if(!data) { close(fd); return CACHE_INVALID; }
    bool okay=persist_read_all(fd,data,size);
    close(fd);
    station_cache_status_t status=CACHE_INVALID;
    if(!okay || memcmp(data,"R4GCACHE",8)) goto done;
    if(get(data+8,4)!=VERSION) { status=CACHE_FUTURE; goto done; }
    if(get(data+12,4)!=(unsigned)kind || get(data+16,4)!=size ||
       get(data+20,4)>(kind==STATION_FM?STATION_CACHE_MAX:STATION_CACHE_DAB_MAX) ||
       size!=HEADER+get(data+20,4)*ENTRY || get(data+24,4)!=0x0000080a ||
       get(data+28,4)!=(kind==STATION_FM?1u:2u)) goto done;
    memcpy(expected,data+HASH_AT,32); memset(data+HASH_AT,0,32);
    if(!digest(data,size,hash) || memcmp(expected,hash,32)) goto done;
    identity(hash);
    if(memcmp(data+96,hash,32)) { status=CACHE_FOREIGN; goto done; }
    /* Reserved bytes must remain zero in version 1. */
    for(unsigned i=92;i<96;i++) if(data[i]) goto done;
    for(unsigned i=128;i<HASH_AT;i++) if(data[i]) goto done;
    station_cache_t *s=calloc(1,sizeof(*s));
    if(!s) goto done;
    s->kind=kind; s->count=(unsigned)get(data+20,4);
    s->generation=get(data+32,8); s->utc_seconds=get(data+40,8); s->monotonic_seconds=get(data+48,8);
    memcpy(s->boot_id,data+56,36);
    for(unsigned i=0;i<s->count;i++) {
        const unsigned char *p=data+HEADER+i*ENTRY;
        s->entries[i].key=(unsigned)get(p,4);
        memcpy(s->entries[i].service_hash,p+4,32);
        memcpy(s->entries[i].name,p+36,96); memcpy(s->entries[i].ensemble,p+132,64);
    }
    if(valid(s)) { *out=*s; status=CACHE_VALID; }
    free(s);
done:
    free(data); return status;
}
station_cache_status_t station_cache_load(const char *path,station_kind_t kind,station_cache_t *out)
{
    if(!filename(kind)) return CACHE_INVALID;
    int dir=directory(path);
    if(dir<0) return errno==ENOENT?CACHE_MISSING:CACHE_INVALID;
    station_cache_status_t result=read_at(dir,filename(kind),kind,out);
    if(result==CACHE_INVALID) {
        char backup[64];
        snprintf(backup,sizeof(backup),"%s.previous",filename(kind));
        if(read_at(dir,backup,kind,out)==CACHE_VALID) result=CACHE_RECOVERED;
    }
    close(dir); return result;
}
bool station_cache_save(const char *path,const station_cache_t *s)
{
    if(!valid(s)) return false;
    int dir=directory(path);
    if(dir<0) return false;
    station_cache_t *old=calloc(1,sizeof(*old));
    if(!old) { close(dir); return false; }
    station_cache_status_t status=read_at(dir,filename(s->kind),s->kind,old);
    bool okay=(status==CACHE_MISSING && s->generation==1) ||
        (status==CACHE_VALID && old->generation<UINT64_MAX && s->generation==old->generation+1);
    free(old);
    size_t size=HEADER+s->count*ENTRY;
    struct statvfs space;
    if(!okay || fstatvfs(dir,&space) || (uint64_t)space.f_bavail*space.f_frsize<size+1048576) {
        close(dir); return false;
    }
    unsigned char *data=calloc(1,size);
    if(!data) { close(dir); return false; }
    memcpy(data,"R4GCACHE",8); put(data+8,VERSION,4); put(data+12,s->kind,4); put(data+16,size,4);
    put(data+20,s->count,4); put(data+24,0x0000080a,4); put(data+28,s->kind==STATION_FM?1:2,4);
    put(data+32,s->generation,8); put(data+40,s->utc_seconds,8); put(data+48,s->monotonic_seconds,8);
    memcpy(data+56,s->boot_id,36); identity(data+96);
    for(unsigned i=0;i<s->count;i++) {
        unsigned char *p=data+HEADER+i*ENTRY;
        put(p,s->entries[i].key,4); memcpy(p+4,s->entries[i].service_hash,32);
        memcpy(p+36,s->entries[i].name,strlen(s->entries[i].name));
        memcpy(p+132,s->entries[i].ensemble,strlen(s->entries[i].ensemble));
    }
    unsigned char hash[32]={0}; okay=digest(data,size,hash); memcpy(data+HASH_AT,hash,32);
    char temp[64],backup[64],link[64];
    snprintf(temp,sizeof(temp),".%s.tmp",filename(s->kind));
    snprintf(backup,sizeof(backup),"%s.previous",filename(s->kind));
    snprintf(link,sizeof(link),".%s.previous.tmp",filename(s->kind));
    int fd=okay?openat(dir,temp,O_WRONLY|O_CREAT|O_EXCL|O_NOFOLLOW|O_CLOEXEC,0600):-1;
    okay=fd>=0 && persist_write_all(fd,data,size) && fsync(fd)==0;
    free(data);
    if(fd>=0 && close(fd)) okay=false;
    if(okay && status==CACHE_VALID)
        okay=linkat(dir,filename(s->kind),dir,link,0)==0 && renameat(dir,link,dir,backup)==0 && fsync(dir)==0;
    if(okay) okay=renameat(dir,temp,dir,filename(s->kind))==0 && fsync(dir)==0;
    /* A pre-existing temporary belongs to an interrupted transaction: preserve
     * it, never delete another writer's file or retry silently. */
    /* Keep our incomplete temporary for explicit inspection/recovery. */
    close(dir); return okay;
}

#ifndef STATION_CACHE_TEST
static void *commit(void *context)
{
    station_cache_writer_t *w=context;
    w->success=false;
    if(radio_persist_begin()) {
        const char *path="/persist/radio4g-data/v1";
        int parent=directory("/persist/radio4g-data");
        if(parent>=0) {
            close(parent);
            if(!mkdir(path,0700) || errno==EEXIST) w->success=station_cache_save(path,&w->snapshot);
            radio_persist_published(w->success);
        }
        bool ended=radio_persist_end();
        w->success=w->success && ended && persist_result_success(radio_persist_last_result());
    }
    fprintf(stderr,"STATION_CACHE_COMMIT kind=%u generation=%llu count=%u success=%u\n",
        w->snapshot.kind,(unsigned long long)w->snapshot.generation,w->snapshot.count,w->success);
    atomic_store(&w->done,true); return NULL;
}
void station_cache_writer_init(station_cache_writer_t *w)
{ memset(w,0,sizeof(*w)); atomic_init(&w->done,false); }
bool station_cache_writer_start(station_cache_writer_t *w,const station_cache_t *s)
{
    if(w->running || w->blocked || !valid(s)) return false;
    w->snapshot=*s; atomic_store(&w->done,false);
    if(pthread_create(&w->thread,NULL,commit,w)) { w->blocked=true; return false; }
    w->running=true; return true;
}
bool station_cache_writer_poll(station_cache_writer_t *w)
{
    if(!w->running || !atomic_load(&w->done)) return false;
    int result=pthread_tryjoin_np(w->thread,NULL);
    if(result==EBUSY) return false;
    if(result) { w->blocked=true; return false; }
    w->running=false; if(!w->success) w->blocked=true; return true;
}
bool station_cache_writer_close(station_cache_writer_t *w)
{
    if(!w->running) return !w->blocked;
    if(!radio_thread_reap(w->thread,5000)) { w->blocked=true; return false; }
    w->running=false;
    if(!w->success) w->blocked=true;
    return !w->blocked;
}
#endif
