#define _GNU_SOURCE
#include "camera/camera.h"
#include <assert.h>
#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <sys/wait.h>
#include <unistd.h>
static unsigned begin_count,end_count;
static bool begin_ok,end_ok=true;
bool radio_persist_begin(void) { begin_count++; return begin_ok; }
bool radio_persist_end(void) { end_count++; return end_ok; }
bool radio_media_begin(void) { return radio_persist_begin(); }
bool radio_media_end(void) { return radio_persist_end(); }
static void raw(const char *dir,const char *name,size_t bytes)
{
    char path[512]; snprintf(path,sizeof(path),"%s/%s",dir,name);
    FILE *f=fopen(path,"wb"); assert(f);
    for(size_t i=0;i<bytes;i++) fputc(i%4==1?16:i%4==3?235:128,f);
    assert(!fclose(f));
}
int main(void)
{
    char tmp[]="/tmp/gallery-test-XXXXXX"; assert(mkdtemp(tmp));
    char capture[512],root[512]; snprintf(capture,sizeof(capture),"%s/capture",tmp); snprintf(root,sizeof(root),"%s/photos",tmp);
    assert(!mkdir(capture,0700)); raw(capture,"first.uyvy",CAM_BYTES); raw(capture,"last.uyvy",CAM_BYTES-1);
    assert(!cam_gallery_save(root,capture,1,false,false));
    raw(capture,"last.uyvy",CAM_BYTES);
    for(unsigned i=1;i<=26;i++) assert(cam_gallery_save(root,capture,i,false,false));
    assert(cam_gallery_save(root,capture,27,false,false));
    cam_snapshot_t s={0}; assert(cam_gallery_scan(root,&s) && s.count==27 && s.used<CAM_QUOTA);
    assert(cam_gallery_delete(root,1,false)); assert(cam_gallery_save(root,capture,28,true,false));
    assert(!cam_gallery_save(root,capture,29,false,true));
    assert(cam_gallery_delete(root,2,false));
    assert(!cam_gallery_save(root,capture,29,false,true)); assert(begin_count==2 && end_count==0);
    for(unsigned phase=0;phase<2;phase++) {
        pid_t child=fork(); assert(child>=0);
        if(!child) { setenv("CAM_TEST_CRASH",phase?"after-rename":"before-rename",1); cam_gallery_save(root,capture,30+phase,false,false); _exit(1); }
        int status; assert(waitpid(child,&status,0)==child && WIFEXITED(status) && WEXITSTATUS(status)==77);
        assert(cam_gallery_scan(root,&s));
        if(!phase) { assert(s.corrupt==1); /* simulated restart ignores incomplete transaction */
            char partial[600]; const char *files[]={"record","raw.uyvy","first.uyvy","thumb.rgb565"};
            for(unsigned i=0;i<4;i++) { snprintf(partial,sizeof(partial),"%s/.00000030.tmp/%s",root,files[i]); assert(!unlink(partial)); }
            snprintf(partial,sizeof(partial),"%s/.00000030.tmp",root); assert(!rmdir(partial));
        } else assert(s.count==27);
    }
    assert(cam_gallery_delete(root,3,false));
    begin_ok=true; setenv("CAM_TEST_VOLUME",tmp,1);
    setenv("CAM_TEST_NO_SPACE","1",1);
    assert(!cam_gallery_save(root,capture,40,false,true) && errno==ENOSPC); assert(end_count==1);
    unsetenv("CAM_TEST_NO_SPACE"); end_ok=false;
    assert(!cam_gallery_save(root,capture,40,false,true)); assert(end_count==2);
    assert(cam_gallery_scan(root,&s) && s.count==27); /* complete file survives, success is withheld until ro */
    end_ok=true; assert(cam_gallery_delete(root,40,true)); assert(end_count==3);
    assert(cam_gallery_save(root,capture,41,false,true)); assert(end_count==4);
    puts("PASS: short frame, quota, reserve, explicit delete, persistence begin/end failures and crash before/after atomic rename");
    return 0;
}
