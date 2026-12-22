#define _GNU_SOURCE
#include <assert.h>
#include <errno.h>
#include <fcntl.h>
#include <stdarg.h>
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/mount.h>
#include <sys/wait.h>
#include <sys/stat.h>
#include <unistd.h>
#include "device_identity.h"
static char root[128];
static unsigned rw_count,sync_count;
static bool sync_fails,readonly_fails;
static const char *map(const char *path,char *out)
{ assert(snprintf(out,512,"%s%s",root,path)<512); return out; }
static FILE *fake_fopen(const char *path,const char *mode)
{ char out[512]; return fopen(map(path,out),mode); }
static int fake_open(const char *path,int flags,...)
{ char out[512]; return open(map(path,out),flags,0600); }
static void put(const char *path,const void *data,size_t size)
{ FILE *f=fake_fopen(path,"wb"); assert(f); assert(fwrite(data,1,size,f)==size); assert(!fclose(f)); }
static void mounts(bool ro);
static int fake_mount(const char *a,const char *b,const char *c,unsigned long flags,const void *d)
{
    assert(!a && !strcmp(b,"/data") && !c && !d);
    assert((flags&(MS_REMOUNT|MS_NOSUID|MS_NODEV|MS_NOEXEC))==(MS_REMOUNT|MS_NOSUID|MS_NODEV|MS_NOEXEC));
    if(!(flags&MS_RDONLY)) rw_count++;
    else if(readonly_fails) { errno=EIO; return -1; }
    mounts(flags&MS_RDONLY); return 0;
}
static int fake_syncfs(int fd)
{
    char path[512],target[512];
    snprintf(path,sizeof(path),"/proc/self/fd/%d",fd);
    ssize_t size=readlink(path,target,sizeof(target)-1);
    assert(size>0);
    target[size]=0;
    assert(!strcmp(target,map("/data",path)));
    sync_count++;
    if(sync_fails) { errno=EIO; return -1; }
    return 0;
}
#define fopen fake_fopen
#define open fake_open
#define mount fake_mount
#define syncfs fake_syncfs
#include "src/platform/storage/persistent_state.c"
#undef fopen
#undef open
#undef mount
#undef syncfs
static void mounts(bool ro)
{
    char line[160]; int n=snprintf(line,sizeof(line),"/dev/mmcblk2p4 /data ext4 %s,nosuid,nodev,noexec 0 0\n",ro?"ro":"rw");
    put("/proc/mounts",line,(size_t)n);
}
static void directory(const char *path)
{
    char out[512]; map(path,out);
    for(char *p=out+1;*p;p++) if(*p=='/') { *p=0; assert(!mkdir(out,0700)||errno==EEXIST); *p='/'; }
    assert(!mkdir(out,0700)||errno==EEXIST);
}
int main(void)
{
    strcpy(root,"/tmp/radio-media-identity-XXXXXX"); assert(mkdtemp(root));
    directory("/sys/class/block/mmcblk2/device"); directory("/sys/class/block/mmcblk2p4");
    directory("/dev"); directory("/run"); directory("/proc"); directory("/data");
    put("/sys/class/block/mmcblk2/device/cid",RADIO_DEVICE_CID,32);
    put("/sys/class/block/mmcblk2p4/start",RADIO_P4_START,strlen(RADIO_P4_START));
    put("/sys/class/block/mmcblk2p4/size",RADIO_P4_SECTORS,strlen(RADIO_P4_SECTORS));
    unsigned char block[2048]={0},uuid[16]={RADIO_MEDIA_UUID_BYTES};
    memcpy(block+1128,uuid,16); block[1082]=1;
    put("/dev/mmcblk2p4",block,sizeof(block)); mounts(true);
    assert(radio_media_ready());
    block[1128]^=1; put("/dev/mmcblk2p4",block,sizeof(block));
    assert(!radio_media_ready() && !radio_media_begin() && rw_count==0);
    block[1128]^=1; block[1082]=0; put("/dev/mmcblk2p4",block,sizeof(block));
    assert(!radio_media_begin() && rw_count==0); /* dirty ext4 fails before remount */
    block[1082]=1; put("/dev/mmcblk2p4",block,sizeof(block));
    int reader=radio_media_read_begin();
    assert(reader>=0);
    assert(!radio_media_begin() && radio_media_last_result().error==PERSIST_ERROR_LOCK);
    close(reader);
    int ready[2]; assert(!pipe(ready));
    pid_t holder=fork(); assert(holder>=0);
    if(!holder) {
        close(ready[0]);
        int held=radio_media_read_begin(); assert(held>=0);
        assert(write(ready[1],"1",1)==1);
        usleep(80000);
        close(held); _exit(0);
    }
    close(ready[1]);
    char signal;
    assert(read(ready[0],&signal,1)==1);
    close(ready[0]);
    assert(radio_media_begin() && rw_count==1);
    assert(!radio_media_ready() && radio_media_read_begin()<0);
    radio_media_published(true);
    assert(radio_media_end() && radio_media_ready() && sync_count==1);
    assert(persist_result_success(radio_media_last_result()));
    int holder_status;
    assert(waitpid(holder,&holder_status,0)==holder && WIFEXITED(holder_status) &&
        WEXITSTATUS(holder_status)==0);
    put("/sys/class/block/mmcblk2/device/cid","wrong",5);
    assert(!radio_media_begin() && rw_count==1);
    put("/sys/class/block/mmcblk2/device/cid",RADIO_DEVICE_CID,32);
    for(unsigned fault=0;fault<3;fault++) {
        pid_t child=fork(); assert(child>=0);
        if(!child) {
            assert(radio_media_begin());
            sync_fails=fault==1;
            readonly_fails=fault==2;
            radio_media_published(fault!=0);
            assert(!radio_media_end());
            persist_result_t result=radio_media_last_result();
            assert(!result.commit_confirmed && result.release_confirmed==(fault!=2));
            assert(result.error==(fault==0?PERSIST_ERROR_IO:
                fault==1?PERSIST_ERROR_SYNC:PERSIST_ERROR_READONLY));
            _exit(0);
        }
        int status;
        assert(waitpid(child,&status,0)==child && WIFEXITED(status) && WEXITSTATUS(status)==0);
        assert(!radio_media_begin() && rw_count==1);
        assert(radio_media_last_result().error==PERSIST_ERROR_IO);
        /* Simulate a fresh boot for the next fault. */
        put("/run/radio4g-media.lock","",0);
        mounts(true);
    }
    puts("MEDIA_IDENTITY_PASS read leases, p4-only sync, and uncertain commit refusal across workers");
    return 0;
}
