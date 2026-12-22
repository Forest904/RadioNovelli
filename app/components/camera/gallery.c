#define _GNU_SOURCE
#include "components/camera/camera.h"
#include "src/platform/storage/persistent_state.h"
#include "src/platform/storage/persist_file.h"
#include <mbedtls/sha256.h>
#include <dirent.h>
#include <errno.h>
#include <fcntl.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <sys/statvfs.h>
#include <unistd.h>
#include <time.h>

static void timestamp(char out[64],uint64_t monotonic)
{
    snprintf(out,64,"UTC non attestata; monotonic=%llu",(unsigned long long)monotonic);
    long long wall,mono; char boot[80],current[80],source[40];
    FILE *f=fopen("/run/radio4g-time-trust","r"); if(!f) return;
    int n=fscanf(f,"%lld %lld %79s %39s",&wall,&mono,boot,source); fclose(f);
    if(n!=4) return;
    f=fopen("/proc/sys/kernel/random/boot_id","r"); if(!f) return;
    n=fscanf(f,"%79s",current); fclose(f);
    long long elapsed=(long long)(monotonic/1000)-mono; time_t now=time(NULL);
    if(n!=1 || strcmp(boot,current) || elapsed<0 || elapsed>=86400 || llabs((long long)now-wall-elapsed)>5) return;
    if(strcmp(source,"ui-manual-confirmed") && strcmp(source,"ui-network-ntp") && strcmp(source,"serial")) return;
    struct tm tm; if(gmtime_r(&now,&tm)) strftime(out,64,"%Y-%m-%d %H:%M:%S UTC attestata",&tm);
}

static bool path(char *out,size_t n,const char *root,uint32_t id,const char *file)
{ return snprintf(out,n,"%s/%08u/%s",root,id,file)<(int)n; }
static bool read_bytes(const char *name,void *data,size_t size)
{
    int fd=open(name,O_RDONLY|O_CLOEXEC|O_NOFOLLOW); struct stat st;
    bool ok=fd>=0 && !fstat(fd,&st) && S_ISREG(st.st_mode) && st.st_size==(off_t)size;
    if(ok) ok=persist_read_all(fd,data,size);
    if(fd>=0) close(fd);
    return ok;
}
static bool write_bytes(const char *name,const void *data,size_t size)
{
    int fd=open(name,O_WRONLY|O_CREAT|O_EXCL|O_CLOEXEC|O_NOFOLLOW,0600);
    bool ok=fd>=0 && persist_write_all(fd,data,size);
    if(ok && fsync(fd)) ok=false;
    if(fd>=0 && close(fd)) ok=false;
    return ok;
}
static bool sync_dir(const char *name)
{ return persist_sync_directory(name); }
static bool end_transaction(void)
{
    bool ok=radio_media_end();
#ifndef CAMERA_TESTING
    FILE *f=fopen("/proc/mounts","r"); char source[80],mountpoint[80],kind[20],options[160]; bool readonly=false;
    if(f) {
        while(fscanf(f,"%79s %79s %19s %159s %*d %*d",source,mountpoint,kind,options)==4)
            if(!strcmp(source,"/dev/mmcblk2p4") && !strcmp(mountpoint,"/data") && !strncmp(options,"ro,",3)) readonly=true;
        fclose(f);
    }
    ok=ok && readonly;
#endif
    return ok;
}
static void digest(const void *data,size_t size,char out[65])
{
    unsigned char hash[32];
    if(mbedtls_sha256(data,size,hash,0)) { out[0]=0; return; }
    for(unsigned i=0;i<32;i++) snprintf(out+i*2,3,"%02x",hash[i]);
}
static bool record_metadata(const char *root,uint32_t id,cam_record_t *record)
{
    char name[512],directory[512];
    struct stat st;
    snprintf(directory,sizeof(directory),"%s/%08u",root,id);
    bool valid=!lstat(root,&st) && S_ISDIR(st.st_mode) && !lstat(directory,&st) &&
        S_ISDIR(st.st_mode) && path(name,sizeof(name),root,id,"record") &&
        read_bytes(name,record,sizeof(*record)) && record->id==id &&
        record->width==CAM_WIDTH && record->height==CAM_HEIGHT && record->bytes==CAM_BYTES &&
        record->pattern<=1 && record->hash[64]==0 && record->first_hash[64]==0 &&
        record->controls[sizeof(record->controls)-1]==0 && record->time[63]==0 && record->build[63]==0;
    if(!valid) return false;
    const char *files[]={"raw.uyvy","first.uyvy","thumb.rgb565"};
    const size_t sizes[]={CAM_BYTES,CAM_BYTES,CAM_THUMB_BYTES};
    for(unsigned i=0;i<3;i++) {
        if(!path(name,sizeof(name),root,id,files[i]) || lstat(name,&st) ||
           !S_ISREG(st.st_mode) || st.st_size!=(off_t)sizes[i]) return false;
    }
    return true;
}
static bool record_read(const char *root,uint32_t id,cam_record_t *record,uint16_t *rgb)
{
    if(!record_metadata(root,id,record)) return false;
    char name[512],hash[65];
    unsigned char *raw=malloc(CAM_BYTES);
    uint16_t *thumb=malloc(CAM_THUMB_BYTES);
    if(!raw || !thumb) { free(raw); free(thumb); return false; }
    bool ok;
    ok=path(name,sizeof(name),root,id,"raw.uyvy") && read_bytes(name,raw,CAM_BYTES);
    if(ok) { digest(raw,CAM_BYTES,hash); ok=!strcmp(hash,record->hash); }
    if(ok && rgb) ok=cam_convert(raw,CAM_BYTES,rgb,CAM_WIDTH,CAM_HEIGHT);
    if(ok) cam_raw_thumbnail(raw,thumb);
    if(ok) ok=path(name,sizeof(name),root,id,"first.uyvy") && read_bytes(name,raw,CAM_BYTES);
    if(ok) { digest(raw,CAM_BYTES,hash); ok=!strcmp(hash,record->first_hash); }
    if(ok) ok=path(name,sizeof(name),root,id,"thumb.rgb565") && read_bytes(name,raw,CAM_THUMB_BYTES);
    if(ok) ok=!memcmp(raw,thumb,CAM_THUMB_BYTES);
    free(raw); free(thumb); return ok;
}
bool cam_gallery_thumbnail(const char *root,uint32_t id,uint16_t *thumb)
{
    char name[512];
    cam_record_t record;
    return record_metadata(root,id,&record) && path(name,sizeof(name),root,id,"thumb.rgb565") &&
        read_bytes(name,thumb,CAM_THUMB_BYTES);
}

bool cam_gallery_load(const char *root,uint32_t id,cam_record_t *record,uint16_t *rgb)
{
    return rgb && record_read(root,id,record,rgb);
}
static int record_order(const void *a,const void *b)
{ const cam_record_t *x=a,*y=b; return x->id>y->id?1:x->id<y->id?-1:0; }
typedef enum { GALLERY_QUOTA, GALLERY_METADATA, GALLERY_FULL } gallery_scan_mode_t;
static bool gallery_scan(const char *root,cam_snapshot_t *s,gallery_scan_mode_t mode)
{
    s->count=0; s->used=0; s->corrupt=0;
    DIR *dir=opendir(root); if(!dir) return errno==ENOENT;
    struct dirent *ent;
    while((ent=readdir(dir))) {
        if(!strcmp(ent->d_name,".") || !strcmp(ent->d_name,"..")) continue;
        uint32_t id=0; char extra; char canonical[16];
        bool name_ok=sscanf(ent->d_name,"%u%c",&id,&extra)==1 && id>0;
        snprintf(canonical,sizeof(canonical),"%08u",id);
        name_ok=name_ok && !strcmp(canonical,ent->d_name);
        /* Partial entries consume quota too; never silently erase them. */
        char sub[512]; snprintf(sub,sizeof(sub),"%s/%s",root,ent->d_name);
        struct stat st; if(!lstat(sub,&st) && S_ISDIR(st.st_mode)) {
            DIR *child=opendir(sub); struct dirent *f;
            if(child) { while((f=readdir(child))) {
                char file[800]; snprintf(file,sizeof(file),"%s/%s",sub,f->d_name);
                if(!lstat(file,&st) && S_ISREG(st.st_mode)) {
                    uint64_t total=(uint64_t)s->used+st.st_size; s->used=total>UINT32_MAX?UINT32_MAX:(uint32_t)total;
                }
            } closedir(child); }
        }
        if(mode==GALLERY_QUOTA) { if(name_ok && s->count<CAM_MAX) s->count++; continue; }
        cam_record_t r={0};
        if(!name_ok || s->count==CAM_MAX || !(mode==GALLERY_FULL?
            record_read(root,id,&r,NULL):record_metadata(root,id,&r))) { s->corrupt++; continue; }
        s->records[s->count++]=r;
    }
    closedir(dir);
    if(mode==GALLERY_QUOTA) return true;
    qsort(s->records,s->count,sizeof(s->records[0]),record_order); return true;
}
bool cam_gallery_scan(const char *root,cam_snapshot_t *s)
{ return gallery_scan(root,s,GALLERY_FULL); }

bool cam_gallery_index(const char *root,cam_snapshot_t *s)
{ return gallery_scan(root,s,GALLERY_METADATA); }

bool cam_gallery_verify(const char *root,const cam_record_t *indexed)
{
    cam_record_t verified;
    return record_read(root,indexed->id,&verified,NULL) &&
        !memcmp(&verified,indexed,sizeof(verified));
}
static bool mkdir_private(const char *name)
{
    if(mkdir(name,0700) && errno!=EEXIST) return false;
    struct stat st; return !lstat(name,&st) && S_ISDIR(st.st_mode) && st.st_uid==geteuid() && !(st.st_mode&077);
}
static void remove_partial(const char *dir)
{
    const char *names[]={"record","raw.uyvy","thumb.rgb565","first.uyvy"};
    for(unsigned i=0;i<4;i++) { char file[600]; if(snprintf(file,sizeof(file),"%s/%s",dir,names[i])<(int)sizeof(file)) unlink(file); }
    rmdir(dir);
}
bool cam_gallery_save(const char *root,const char *capture,uint32_t id,bool pattern,bool persistent)
{
    cam_snapshot_t s={0};
    /* Below capacity even counting every candidate, hashes cannot affect quota.
     * At capacity verify candidates to preserve the treatment of corrupt entries. */
    if(!gallery_scan(root,&s,GALLERY_QUOTA) || (s.count>=CAM_MAX && !cam_gallery_scan(root,&s))) return false;
    if(s.count>=CAM_MAX || s.used>CAM_QUOTA-(CAM_BYTES*2+CAM_THUMB_BYTES+sizeof(cam_record_t))) {
        errno=ENOSPC; return false;
    }
    uint8_t *raw=malloc(CAM_BYTES),*first=malloc(CAM_BYTES); uint16_t *thumb=malloc(CAM_THUMB_BYTES);
    char name[600],temp[512],final[512]; bool begun=false,ok=false,published=false; cam_record_t r={0};
    const char *stage="capture-read";
    uint64_t began_at=cam_now(),prepared_at=0,written_at=0,verified_at=0;
    snprintf(name,sizeof(name),"%s/last.uyvy",capture);
    if(!raw || !first || !thumb || !read_bytes(name,raw,CAM_BYTES)) goto done;
    snprintf(name,sizeof(name),"%s/first.uyvy",capture);
    if(!read_bytes(name,first,CAM_BYTES)) goto done;
    cam_raw_thumbnail(raw,thumb);
    r.id=id; r.pattern=pattern; r.bytes=CAM_BYTES; r.width=CAM_WIDTH; r.height=CAM_HEIGHT; r.monotonic_ms=cam_now();
    digest(raw,CAM_BYTES,r.hash); digest(first,CAM_BYTES,r.first_hash);
    snprintf(r.build,sizeof(r.build),"camera-v1 BT.601 limited RGB565; frame=10 first=1");
    timestamp(r.time,r.monotonic_ms);
    snprintf(name,sizeof(name),"%s/controls",capture); FILE *f=fopen(name,"r");
    if(f) { size_t n=fread(r.controls,1,sizeof(r.controls)-1,f); r.controls[n]=0; fclose(f); }
    if(!strncmp(r.controls,"capture_source=preview\n",23))
        snprintf(r.build,sizeof(r.build),"camera-v1 BT.601 limited RGB565; live frame + stream first");
#ifdef CAMERA_TESTING
    const char *hold=getenv("CAM_TEST_HOLD_SAVE");
    if(hold) for(unsigned i=0;i<200 && access(hold,F_OK)==0;i++) usleep(10000);
#endif
    prepared_at=cam_now();
    if(persistent) {
        stage="media-begin";
        if(!radio_media_begin()) { errno=ENODEV; goto done; }
        begun=true;
        const char *volume="/data";
#ifdef CAMERA_TESTING
        if(getenv("CAM_TEST_VOLUME")) volume=getenv("CAM_TEST_VOLUME");
#endif
        stage="space";
        if(!persist_has_space(volume,512u*1024u*1024u+CAM_BYTES*2+CAM_THUMB_BYTES)) {
            errno=ENOSPC; goto done;
        }
#ifdef CAMERA_TESTING
        if(getenv("CAM_TEST_NO_SPACE")) { errno=ENOSPC; goto done; }
        if(!getenv("CAM_TEST_VOLUME"))
#endif
        if(!mkdir_private("/data/radio4g") || !mkdir_private("/data/radio4g/v1")) goto done;
    }
    stage="directories";
    if(!mkdir_private(root)) goto done;
    snprintf(temp,sizeof(temp),"%s/.%08u.tmp",root,id); snprintf(final,sizeof(final),"%s/%08u",root,id);
    if(access(final,F_OK)==0 || mkdir(temp,0700)) goto done;
    stage="record-write";
#ifdef CAMERA_TESTING
    if(getenv("CAM_TEST_FAIL") && !strcmp(getenv("CAM_TEST_FAIL"),"write")) { errno=EIO; goto done; }
#endif
    snprintf(name,sizeof(name),"%s/raw.uyvy",temp); ok=write_bytes(name,raw,CAM_BYTES);
    snprintf(name,sizeof(name),"%s/first.uyvy",temp); ok=ok && write_bytes(name,first,CAM_BYTES);
    snprintf(name,sizeof(name),"%s/thumb.rgb565",temp); ok=ok && write_bytes(name,thumb,CAM_THUMB_BYTES);
    snprintf(name,sizeof(name),"%s/record",temp); ok=ok && write_bytes(name,&r,sizeof(r));
    ok=ok && sync_dir(temp);
#ifdef CAMERA_TESTING
    if(ok && getenv("CAM_TEST_CRASH") && !strcmp(getenv("CAM_TEST_CRASH"),"before-rename")) _exit(77);
#endif
    if(ok) stage="publish-sync";
#ifdef CAMERA_TESTING
    if(ok && getenv("CAM_TEST_FAIL") && !strcmp(getenv("CAM_TEST_FAIL"),"rename")) {
        errno=EIO; ok=false;
    }
#endif
    if(ok) { ok=rename(temp,final)==0; published=ok; }
#ifdef CAMERA_TESTING
    if(ok && getenv("CAM_TEST_FAIL") && !strcmp(getenv("CAM_TEST_FAIL"),"sync")) {
        errno=EIO; ok=false;
    }
#endif
    if(ok) ok=sync_dir(root);
    written_at=cam_now();
    if(ok) stage="record-verify";
    if(ok) { cam_record_t verified; ok=record_read(root,id,&verified,NULL) && !memcmp(&verified,&r,sizeof(r)); }
#ifdef CAMERA_TESTING
    if(ok && getenv("CAM_TEST_CRASH") && !strcmp(getenv("CAM_TEST_CRASH"),"after-rename")) _exit(77);
#endif
    /* Keep a failed multi-file transaction for explicit recovery. */
done:;
    int failure_errno=ok?0:errno;
    verified_at=cam_now();
    if(begun && published) radio_media_published(ok);
    if(begun && !end_transaction()) { ok=false; failure_errno=EIO; stage="media-end"; }
    fprintf(stderr,"CAM_SAVE_RESULT mono_ms=%llu id=%u stage=%s ok=%u errno=%d begin=%llu prepared=%llu written=%llu verified=%llu\n",
        (unsigned long long)cam_now(),id,stage,ok,failure_errno,(unsigned long long)began_at,
        (unsigned long long)prepared_at,(unsigned long long)written_at,(unsigned long long)verified_at);
    free(raw); free(first); free(thumb);
    if(!ok) errno=failure_errno;
    return ok;
}
bool cam_gallery_index_saved(const char *root,uint32_t id,cam_snapshot_t *s)
{
    char name[512];
    cam_record_t record;
    if(s->count>=CAM_MAX || !path(name,sizeof(name),root,id,"record") ||
       !read_bytes(name,&record,sizeof(record)) || record.id!=id) return false;
    s->records[s->count++]=record;
    s->used+=CAM_BYTES*2+CAM_THUMB_BYTES+sizeof(record);
    return true;
}

/* Keep orientation outside the legacy record directories so a v1 service
 * can still remove a photo. Key by the capture identity as IDs can be reused. */
static bool orientation_path(char *out,size_t size,const char *root,const cam_record_t *r)
{
    int len=snprintf(out,size,"%s-orientation/%08u",root,r->id);
    return len>0 && (size_t)len<size;
}
typedef struct {
    uint64_t captured_at;
    char hash[65];
    uint8_t turns;
} camera_orientation_t;

unsigned cam_gallery_orientation(const char *root,const cam_record_t *r)
{
    char name[512];
    camera_orientation_t orientation;
    if(!orientation_path(name,sizeof(name),root,r) ||
       !read_bytes(name,&orientation,sizeof(orientation)) ||
       orientation.captured_at!=r->monotonic_ms ||
       memcmp(orientation.hash,r->hash,sizeof(orientation.hash)) ||
       orientation.turns>3) return 0;
    return orientation.turns;
}

bool cam_gallery_rotate(const char *root,const cam_record_t *r,bool persistent)
{
    char directory[512],name[512],temp[520];
    int len=snprintf(directory,sizeof(directory),"%s-orientation",root);
    if(len<0 || (size_t)len>=sizeof(directory) ||
       !orientation_path(name,sizeof(name),root,r)) return false;
    snprintf(temp,sizeof(temp),"%s.tmp",name);
    camera_orientation_t orientation={.captured_at=r->monotonic_ms,
        .turns=(cam_gallery_orientation(root,r)+1)%4};
    memcpy(orientation.hash,r->hash,sizeof(orientation.hash));
    if(persistent && !radio_media_begin()) return false;
    if(unlink(temp) && errno!=ENOENT) {
        if(persistent) (void)end_transaction();
        return false;
    }
    bool published=mkdir_private(directory) && write_bytes(temp,&orientation,sizeof(orientation)) &&
        !rename(temp,name);
    bool ok=published && sync_dir(directory);
    if(ok) {
        char *parent=strrchr(directory,'/');
        if(parent) { *parent=0; ok=sync_dir(*directory?directory:"/"); }
    }
    if(!published) unlink(temp);
    if(persistent && published) radio_media_published(ok);
    if(persistent && !end_transaction()) ok=false;
    return ok;
}

bool cam_gallery_delete(const char *root,uint32_t id,bool persistent)
{
    cam_record_t r; if(!record_read(root,id,&r,NULL)) return false;
    if(persistent && !radio_media_begin()) return false;
    char dir[512],tomb[512]; snprintf(dir,sizeof(dir),"%s/%08u",root,id); snprintf(tomb,sizeof(tomb),"%s/.%08u.deleted",root,id);
    bool published=!rename(dir,tomb);
    bool ok=published && sync_dir(root);
    if(ok) {
        remove_partial(tomb);
        ok=access(tomb,F_OK)!=0 && sync_dir(root);
        char orientation[512];
        if(ok && orientation_path(orientation,sizeof(orientation),root,&r)) {
            if(!unlink(orientation)) {
                *strrchr(orientation,'/')=0;
                ok=sync_dir(orientation);
            } else if(errno!=ENOENT) ok=false;
        }
    }
    if(persistent && published) radio_media_published(ok);
    if(persistent && !end_transaction()) ok=false;
    return ok;
}
