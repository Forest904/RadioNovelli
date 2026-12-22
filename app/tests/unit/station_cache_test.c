#define _GNU_SOURCE
#include "src/platform/storage/station_cache.h"
#include <mbedtls/sha256.h>
#include <assert.h>
#include <fcntl.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <sys/wait.h>
#include <sys/statvfs.h>
#include <unistd.h>
#include <signal.h>
static bool no_space,fail_sync;
static unsigned sync_count,fail_sync_at;
int __real_fstatvfs(int fd,struct statvfs *space);
int __wrap_fstatvfs(int fd,struct statvfs *space)
{ int result=__real_fstatvfs(fd,space); if(!result && no_space) space->f_bavail=0; return result; }
int __real_fstatvfs64(int fd,struct statvfs64 *space);
int __wrap_fstatvfs64(int fd,struct statvfs64 *space)
{ int result=__real_fstatvfs64(fd,space); if(!result && no_space) space->f_bavail=0; return result; }
int __real_fsync(int fd);
int __wrap_fsync(int fd) { return fail_sync || ++sync_count==fail_sync_at?-1:__real_fsync(fd); }
static station_cache_t sample={.kind=STATION_FM,.count=2,.generation=1,
    .utc_seconds=1792454400,.monotonic_seconds=42,
    .boot_id="12345678-1234-1234-1234-123456789abc",
    .entries={{.key=87600,.service_hash={0x52,0x01},.name="Radio Uno"},
              {.key=98700}}};
static void alter(const char *path,unsigned at,unsigned char value,bool rehash)
{
    unsigned char data[100000],hash[32];
    int fd=open(path,O_RDWR); assert(fd>=0);
    ssize_t size=read(fd,data,sizeof(data)); assert(size>=192);
    data[at]=value;
    if(rehash) { memset(data+160,0,32); assert(!mbedtls_sha256(data,(size_t)size,hash,0)); memcpy(data+160,hash,32); }
    assert(pwrite(fd,data,(size_t)size,0)==size); close(fd);
}
int main(void)
{
    char dir[]="/tmp/radio4g-cache-test-XXXXXX"; assert(mkdtemp(dir));
    char path[256],backup[256],temp[256];
    snprintf(path,sizeof(path),"%s/fm-catalog.v1",dir);
    snprintf(backup,sizeof(backup),"%s/fm-catalog.v1.previous",dir);
    snprintf(temp,sizeof(temp),"%s/.fm-catalog.v1.tmp",dir);
    station_cache_t out={0};
    assert(station_cache_load(dir,STATION_FM,&out)==CACHE_MISSING);
    assert(station_cache_save(dir,&sample));
    assert(!station_cache_save(dir,&sample)); /* Generation cannot repeat. */
    assert(station_cache_load(dir,STATION_FM,&out)==CACHE_VALID);
    assert(out.count==2 && out.entries[1].key==98700 && out.utc_seconds==sample.utc_seconds);
    assert(!strcmp(out.entries[0].name,"Radio Uno") &&
           out.entries[0].service_hash[0]==0x52 && out.entries[0].service_hash[1]==0x01);
    pid_t child=fork(); assert(child>=0);
    if(!child) _exit(station_cache_load(dir,STATION_FM,&out)==CACHE_VALID && out.generation==1?0:1);
    int status; assert(waitpid(child,&status,0)==child && WIFEXITED(status) && WEXITSTATUS(status)==0);
    sample.generation=2; sample.count=0; sample.utc_seconds=0;
    assert(station_cache_save(dir,&sample)); /* Completed zero scan, not missing. */
    assert(station_cache_load(dir,STATION_FM,&out)==CACHE_VALID && out.count==0 && out.utc_seconds==0);
    struct stat st; assert(!stat(backup,&st) && st.st_size==192+2*196);
    sample.generation=3; sample.count=2;
    no_space=true; assert(!station_cache_save(dir,&sample)); no_space=false;
    fail_sync=true; assert(!station_cache_save(dir,&sample)); fail_sync=false;
    assert(station_cache_load(dir,STATION_FM,&out)==CACHE_VALID && out.generation==2);
    assert(!stat(temp,&st) && st.st_size==192+2*196);
    assert(!station_cache_save(dir,&sample)); /* Incomplete transaction is retained. */
    assert(!unlink(temp)); /* Explicit offline recovery in this fixture. */
    int fd=open(temp,O_CREAT|O_EXCL|O_WRONLY,0600); assert(fd>=0); assert(write(fd,"interrupted",11)==11); close(fd);
    assert(!station_cache_save(dir,&sample));
    assert(station_cache_load(dir,STATION_FM,&out)==CACHE_VALID && out.generation==2);
    assert(!stat(temp,&st) && st.st_size==11); assert(!unlink(temp));
    sample.entries[1].key=87600; assert(!station_cache_save(dir,&sample));
    sample.entries[1].key=98701; assert(!station_cache_save(dir,&sample));
    sample.entries[1].key=98700; assert(station_cache_save(dir,&sample));
    sample.generation=4; sync_count=0; fail_sync_at=3;
    assert(!station_cache_save(dir,&sample)); /* Rename happened, durability unconfirmed. */
    fail_sync_at=0;
    assert(station_cache_load(dir,STATION_FM,&out)==CACHE_VALID && out.generation==4);
    assert(!station_cache_save(dir,&sample)); /* Never replay the uncertain commit. */
    alter(path,40,255,false);
    assert(station_cache_load(dir,STATION_FM,&out)==CACHE_RECOVERED && out.generation==3);
    sample.generation=4; assert(!station_cache_save(dir,&sample));
    alter(path,8,2,false); assert(station_cache_load(dir,STATION_FM,&out)==CACHE_FUTURE);
    assert(!station_cache_save(dir,&sample));
    alter(path,8,1,true); alter(path,96,255,true);
    assert(station_cache_load(dir,STATION_FM,&out)==CACHE_FOREIGN);
    assert(!station_cache_save(dir,&sample));
    assert(!unlink(path)); assert(!symlink(backup,path));
    assert(station_cache_load(dir,STATION_FM,&out)==CACHE_RECOVERED && out.generation==3);
    assert(!station_cache_save(dir,&sample)); assert(!unlink(path));
    /* Opening a corrupt FIFO must not block the UI before fstat rejects it. */
    assert(!mkfifo(path,0600));
    child=fork(); assert(child>=0);
    if(!child) {
        alarm(2);
        _exit(station_cache_load(dir,STATION_FM,&out)==CACHE_RECOVERED && out.generation==3?0:1);
    }
    assert(waitpid(child,&status,0)==child && WIFEXITED(status) && WEXITSTATUS(status)==0);
    assert(!unlink(path));
    sample.generation=1; sample.kind=STATION_DAB; sample.count=1;
    sample.entries[0].key=0; snprintf(sample.entries[0].name,96,"Servizio test");
    memset(sample.entries[0].service_hash,0,sizeof(sample.entries[0].service_hash));
    assert(!station_cache_save(dir,&sample)); /* Index/name alone cannot identify a service. */
    const uint8_t info[8]={0,1,0,0,0x52,1,0x51,0x11};
    unsigned char changed_hash[32]; uint8_t changed_info[8];
    memcpy(changed_info,info,8); ++changed_info[5];
    assert(station_cache_dab_hash(info,sample.entries[0].service_hash));
    assert(station_cache_dab_hash(changed_info,changed_hash));
    assert(memcmp(sample.entries[0].service_hash,changed_hash,32));
    assert(station_cache_save(dir,&sample));
    assert(station_cache_load(dir,STATION_DAB,&out)==CACHE_VALID && out.kind==STATION_DAB);
    assert(station_cache_load(dir,STATION_FM,&out)==CACHE_MISSING);
    snprintf(path,sizeof(path),"%s/dab-catalog.v1",dir);
    sample.generation=2;
    snprintf(sample.entries[0].name,sizeof(sample.entries[0].name),"Servizio nuovo");
    assert(station_cache_save(dir,&sample));
    assert(!chmod(path,0644));
    assert(station_cache_load(dir,STATION_DAB,&out)==CACHE_RECOVERED &&
           out.generation==1 && !strcmp(out.entries[0].name,"Servizio test"));
    assert(!station_cache_save(dir,&sample));
    assert(!unlink(path));
    snprintf(path,sizeof(path),"%s/dab-catalog.v1.previous",dir);
    assert(!unlink(path)); assert(!unlink(backup)); assert(!rmdir(dir));
    puts("PASS cache: generations, read-only previous recovery, integrity, identity, version, interrupted temporary, symlink, bounds and separate DAB metadata");
}
