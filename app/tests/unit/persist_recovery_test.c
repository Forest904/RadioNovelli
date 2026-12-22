#define _GNU_SOURCE
#include "src/platform/storage/persist_recovery.h"
#include "src/platform/storage/persistent_state.h"
#include <assert.h>
#include <errno.h>
#include <fcntl.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

static bool identity_ok=true,end_ok=true,fail_sync,published;
static unsigned begins,ends;
bool radio_persist_begin(void) { ++begins; return identity_ok; }
bool radio_media_begin(void) { ++begins; return identity_ok; }
bool radio_persist_end(void) { ++ends; return end_ok; }
bool radio_media_end(void) { ++ends; return end_ok; }
void radio_persist_published(bool value) { published=value; }
void radio_media_published(bool value) { published=value; }
persist_result_t radio_persist_last_result(void)
{ return (persist_result_t){.commit_confirmed=published,.release_confirmed=end_ok}; }
int __real_fsync(int fd);
int __wrap_fsync(int fd) { if(fail_sync) { errno=EIO; return -1; } return __real_fsync(fd); }
static void touch(const char *dir,const char *name)
{
    char path[512]; snprintf(path,sizeof(path),"%s/%s",dir,name);
    int fd=open(path,O_CREAT|O_EXCL|O_WRONLY|O_NOFOLLOW,0600);
    assert(fd>=0); assert(write(fd,"x",1)==1); assert(!close(fd));
}
static bool exists(const char *dir,const char *name)
{ char path[512]; snprintf(path,sizeof(path),"%s/%s",dir,name); return access(path,F_OK)==0; }
int main(void)
{
    char base[]="/tmp/radio4g-recovery-XXXXXX"; assert(mkdtemp(base));
    char p10[512],camera[512],mic[512],child[600];
    snprintf(p10,sizeof(p10),"%s/p10",base); snprintf(camera,sizeof(camera),"%s/camera",base);
    snprintf(mic,sizeof(mic),"%s/mic",base);
    assert(!mkdir(p10,0700) && !mkdir(camera,0700) && !mkdir(mic,0700));
    persist_recovery_test_roots(p10,camera,mic);
    touch(p10,".preferences.v1.123.tmp");
    assert(!persist_recovery_discard(RECOVER_PREFERENCES,"preferences.v1") && begins==0);
    identity_ok=false;
    assert(!persist_recovery_discard(RECOVER_PREFERENCES,".preferences.v1.123.tmp"));
    assert(exists(p10,".preferences.v1.123.tmp") && begins==1 && ends==0);
    identity_ok=true; published=false;
    assert(persist_recovery_discard(RECOVER_PREFERENCES,".preferences.v1.123.tmp"));
    assert(!exists(p10,".preferences.v1.123.tmp") && published && ends==1);
    touch(p10,".wifi.v2.124.tmp"); fail_sync=true; published=true;
    assert(!persist_recovery_discard(RECOVER_WIFI,".wifi.v2.124.tmp"));
    assert(!published && ends==2); fail_sync=false;
    touch(p10,".fm-catalog.v1.tmp"); end_ok=false; published=false;
    assert(!persist_recovery_discard(RECOVER_FM_CACHE,".fm-catalog.v1.tmp"));
    assert(published && ends==3); end_ok=true;
    touch(p10,".preferences.v1.previous.tmp");
    assert(persist_recovery_discard(RECOVER_PREFERENCES_BACKUP,".preferences.v1.previous.tmp"));
    assert(!exists(p10,".preferences.v1.previous.tmp"));
    snprintf(child,sizeof(child),"%s/.00000007.tmp",camera); assert(!mkdir(child,0700));
    touch(child,"raw.uyvy"); touch(child,"unknown");
    assert(!persist_recovery_discard(RECOVER_CAMERA_TEMP,".00000007.tmp"));
    assert(exists(child,"raw.uyvy"));
    int child_fd=open(child,O_RDONLY|O_DIRECTORY); assert(child_fd>=0);
    assert(!unlinkat(child_fd,"unknown",0)); assert(!close(child_fd));
    assert(persist_recovery_discard(RECOVER_CAMERA_TEMP,".00000007.tmp"));
    assert(!exists(camera,".00000007.tmp"));
    snprintf(child,sizeof(child),"%s/.00000008.deleted",camera); assert(!mkdir(child,0700));
    touch(child,"record"); fail_sync=true;
    assert(!persist_recovery_discard(RECOVER_CAMERA_DELETE,".00000008.deleted"));
    assert(!published); fail_sync=false;
    touch(mic,"m000008-s2-g1-f0.wav.tmp");
    assert(!persist_recovery_discard(RECOVER_MIC_WAV,"m8-s2-g1-f0.wav.tmp"));
    assert(persist_recovery_discard(RECOVER_MIC_WAV,"m000008-s2-g1-f0.wav.tmp"));
    puts("PASS explicit recovery: canonical names, identity, sync/RO faults, foreign child and p4 residue");
}
