#define _GNU_SOURCE
#include "src/platform/storage/persist_recovery.h"
#include "src/platform/storage/persistent_state.h"
#include <dirent.h>
#include <errno.h>
#include <fcntl.h>
#include <stdio.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

#ifdef PERSIST_RECOVERY_TEST
static const char *test_p10,*test_camera,*test_microphone;
void persist_recovery_test_roots(const char *p10,const char *camera,const char *microphone)
{ test_p10=p10; test_camera=camera; test_microphone=microphone; }
#endif

static bool canonical(const char *name,persist_residue_t kind)
{
    char expected[128]; unsigned id=0,source=0,boost=0,filter=0,pid=0;
    int end=0;
    if(!name || strlen(name)>=sizeof(expected)) return false;
    switch(kind) {
    case RECOVER_PREFERENCES:
        if(sscanf(name,".preferences.v1.%u.tmp%n",&pid,&end)!=1 || !pid) return false;
        snprintf(expected,sizeof(expected),".preferences.v1.%u.tmp",pid); break;
    case RECOVER_EQUALIZER:
        if(sscanf(name,".equalizer.v1.%u.tmp%n",&pid,&end)!=1 || !pid) return false;
        snprintf(expected,sizeof(expected),".equalizer.v1.%u.tmp",pid); break;
    case RECOVER_EQUALIZER_BACKUP: return !strcmp(name,".equalizer.v1.previous.tmp");
    case RECOVER_WIFI:
        if(sscanf(name,".wifi.v2.%u.tmp%n",&pid,&end)!=1 || !pid) return false;
        snprintf(expected,sizeof(expected),".wifi.v2.%u.tmp",pid); break;
    case RECOVER_FM_CACHE: return !strcmp(name,".fm-catalog.v1.tmp");
    case RECOVER_DAB_CACHE: return !strcmp(name,".dab-catalog.v1.tmp");
    case RECOVER_PREFERENCES_BACKUP: return !strcmp(name,".preferences.v1.previous.tmp");
    case RECOVER_FM_CACHE_BACKUP: return !strcmp(name,".fm-catalog.v1.previous.tmp");
    case RECOVER_DAB_CACHE_BACKUP: return !strcmp(name,".dab-catalog.v1.previous.tmp");
    case RECOVER_CAMERA_TEMP: case RECOVER_CAMERA_DELETE:
        if(sscanf(name,".%u.%n",&id,&end)!=1 || !id) return false;
        snprintf(expected,sizeof(expected),".%08u.%s",id,
            kind==RECOVER_CAMERA_TEMP?"tmp":"deleted"); break;
    case RECOVER_MIC_WAV: case RECOVER_MIC_HASH: case RECOVER_MIC_REPORT:
        if(sscanf(name,"m%u-s%u-g%u-f%u.wav%n",&id,&source,&boost,&filter,&end)!=4 ||
           !id || id>999999 || source>3 || boost>1 || filter>1) return false;
        snprintf(expected,sizeof(expected),"m%06u-s%u-g%u-f%u.wav%s",id,source,boost,filter,
            kind==RECOVER_MIC_WAV?".tmp":kind==RECOVER_MIC_HASH?".sha256.tmp":".txt.tmp"); break;
    default: return false;
    }
    return !strcmp(name,expected);
}

static bool private_dir(int fd)
{
    struct stat st;
    return !fstat(fd,&st) && S_ISDIR(st.st_mode) && st.st_uid==geteuid() && !(st.st_mode&077);
}
static bool private_file(int dir,const char *name)
{
    struct stat st;
    return !fstatat(dir,name,&st,AT_SYMLINK_NOFOLLOW) && S_ISREG(st.st_mode) &&
        st.st_uid==geteuid() && !(st.st_mode&077);
}
static bool camera_residue(int root,const char *name,bool *mutated)
{
    static const char *allowed[]={"record","raw.uyvy","first.uyvy","thumb.rgb565"};
    int child=openat(root,name,O_RDONLY|O_DIRECTORY|O_NOFOLLOW|O_CLOEXEC);
    if(child<0) return false;
    bool okay=private_dir(child);
    DIR *listing=okay?fdopendir(dup(child)):NULL;
    if(!listing) okay=false;
    if(listing) {
        struct dirent *entry;
        while(okay && (entry=readdir(listing))) {
            if(!strcmp(entry->d_name,".") || !strcmp(entry->d_name,"..")) continue;
            bool known=false;
            for(unsigned i=0;i<4;i++) if(!strcmp(entry->d_name,allowed[i])) known=true;
            if(!known || !private_file(child,entry->d_name)) okay=false;
        }
        closedir(listing);
    }
    if(okay) for(unsigned i=0;i<4;i++) {
        if(unlinkat(child,allowed[i],0)) { if(errno!=ENOENT) okay=false; }
        else *mutated=true;
    }
    if(okay) {
        okay=fsync(child)==0;
        if(okay && unlinkat(root,name,AT_REMOVEDIR)==0) *mutated=true;
        else okay=false;
        if(okay) okay=fsync(root)==0;
    }
    close(child); return okay;
}

bool persist_recovery_discard(persist_residue_t kind,const char *name)
{
    if(!canonical(name,kind)) { errno=EINVAL; return false; }
    bool media=kind>=RECOVER_CAMERA_TEMP && kind<=RECOVER_MIC_REPORT;
    if(!(media?radio_media_begin():radio_persist_begin())) return false;
    const char *path=media?(kind<=RECOVER_CAMERA_DELETE?"/data/radio4g/v1/camera":
        "/data/radio4g/v1/microphone"):"/persist/radio4g-data/v1";
#ifdef PERSIST_RECOVERY_TEST
    path=media?(kind<=RECOVER_CAMERA_DELETE?test_camera:test_microphone):test_p10;
#endif
    int root=path?open(path,O_RDONLY|O_DIRECTORY|O_NOFOLLOW|O_CLOEXEC):-1;
    bool okay=root>=0 && private_dir(root);
    bool mutated=false;
    if(okay) {
        if(kind==RECOVER_CAMERA_TEMP || kind==RECOVER_CAMERA_DELETE)
            okay=camera_residue(root,name,&mutated);
        else if(private_file(root,name) && unlinkat(root,name,0)==0) {
            mutated=true; okay=fsync(root)==0;
        } else okay=false;
    }
    if(root>=0) close(root);
    if(!media && mutated) radio_persist_published(okay);
    if(media && mutated) radio_media_published(okay);
    bool ended=media?radio_media_end():radio_persist_end();
    return okay && ended && (media || persist_result_success(radio_persist_last_result()));
}
