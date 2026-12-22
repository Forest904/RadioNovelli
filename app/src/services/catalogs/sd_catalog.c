#define _GNU_SOURCE
#include "src/services/catalogs/sd_catalog.h"
#include <dirent.h>
#include <errno.h>
#include <fcntl.h>
#include <linux/fs.h>
#include <scsi/sg.h>
#include <mntent.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <sys/ioctl.h>
#include <sys/mount.h>
#include <sys/stat.h>
#include <time.h>
#include <unistd.h>

static void pause_ms(unsigned n) { struct timespec t={n/1000,(long)(n%1000)*1000000}; nanosleep(&t,NULL); }
static void state(sd_catalog_t *s,sd_state_t value)
{
    pthread_mutex_lock(&s->lock); s->snapshot.state=value; ++s->snapshot.revision;
    pthread_mutex_unlock(&s->lock); fprintf(stderr,"SD_INDEX state=%u\n",value);
}
static bool text(const char *path,char *out,size_t size)
{
    FILE *f=fopen(path,"r"); if(!f) return false;
    bool ok=fgets(out,(int)size,f)!=NULL; fclose(f);
    if(ok) out[strcspn(out,"\r\n")]=0;
    return ok;
}
static bool attribute(const char *path,const char *name,const char *value)
{
    char p[4096],b[128]; if(snprintf(p,sizeof(p),"%s/%s",path,name)>=(int)sizeof(p)) return false;
    return text(p,b,sizeof(b)) && !strcmp(b,value);
}
/* No guessed /dev/sda: validate the complete observed USB ancestry. */
static bool identify(sd_catalog_t *s)
{
    s->disk[0]=0;
    DIR *d=opendir("/sys/class/block"); if(!d) return false;
    unsigned found=0; struct dirent *e;
    while((e=readdir(d))) {
        if(strncmp(e->d_name,"sd",2) || strpbrk(e->d_name,"0123456789")) continue;
        char p[4096],real[4096]; snprintf(p,sizeof(p),"/sys/class/block/%s",e->d_name);
        if(!attribute(p,"removable","1") || !realpath(p,real) || !strstr(real,"/2184200.usb/")) continue;
        char *end=strstr(real,"/host"); if(!end) continue; *end=0;
        end=strrchr(real,'/'); if(!end) continue; *end=0; /* strip USB interface */
        if(!attribute(real,"idVendor","0424") || !attribute(real,"idProduct","2240")) continue;
        size_t n=strlen(real); if(n<4 || strcmp(real+n-4,"-1.4")) continue;
        char hub[4096]; strcpy(hub,real); end=strrchr(hub,'/'); if(!end) continue; *end=0;
        if(!attribute(hub,"idVendor","0424") || !attribute(hub,"idProduct","2514")) continue;
        if(strlen(e->d_name)>32) continue;
        snprintf(s->disk,sizeof(s->disk),"/dev/%s",e->d_name); ++found;
    }
    closedir(d); if(found!=1) s->disk[0]=0; return found==1;
}
static bool readonly(int fd)
{ int one=1,ro=0; return ioctl(fd,BLKROSET,&one)==0 && ioctl(fd,BLKROGET,&ro)==0 && ro==1; }
static bool present(sd_catalog_t *s)
{
    int fd=open(s->disk,O_RDONLY|O_NONBLOCK|O_CLOEXEC); if(fd<0) return false;
    /* Capacity can be cached after physical removal. TEST UNIT READY reads
     * device status without reading/writing media. Unit attention invalidates
     * the old index, including same-capacity card replacement. */
    unsigned char command[6]={0},sense[32]={0};
    sg_io_hdr_t io={.interface_id='S',.dxfer_direction=SG_DXFER_NONE,
        .cmd_len=sizeof(command),.mx_sb_len=sizeof(sense),.cmdp=command,.sbp=sense,.timeout=1000};
    uint64_t size=0;
    bool ok=ioctl(fd,SG_IO,&io)==0 && (io.info&SG_INFO_OK_MASK)==SG_INFO_OK &&
        ioctl(fd,BLKGETSIZE64,&size)==0 && size>0;
    close(fd); return ok;
}
static bool mounted_elsewhere(const char *device)
{
    FILE *f=setmntent("/proc/mounts","r"); if(!f) return true;
    struct mntent *e; bool found=false;
    while((e=getmntent(f))) if(!strcmp(e->mnt_fsname,device)) found=true;
    endmntent(f); return found;
}
static bool mount_card(sd_catalog_t *s)
{
    if(!identify(s) || !present(s)) return false;
    int fd=open(s->disk,O_RDONLY|O_NONBLOCK|O_CLOEXEC); if(fd<0) return false;
    bool ro=readonly(fd); close(fd); if(!ro || mounted_elsewhere(s->disk)) return false;
    const char *name=s->disk+5; char base[256]; snprintf(base,sizeof(base),"/sys/class/block/%s",name);
    DIR *dir=opendir(base); if(!dir) return false;
    unsigned count=0; struct dirent *e;
    strcpy(s->device,s->disk);
    while((e=readdir(dir))) {
        char path[1024]; snprintf(path,sizeof(path),"%s/%s/partition",base,e->d_name);
        if(access(path,F_OK)==0) {
            if(strlen(e->d_name)>64) { count=2; break; }
            snprintf(s->device,sizeof(s->device),"/dev/%s",e->d_name); ++count;
        }
    }
    closedir(dir);
    if(count>1 || mounted_elsewhere(s->device)) return false; /* ambiguous media fails closed */
    fd=open(s->device,O_RDONLY|O_NONBLOCK|O_CLOEXEC); if(fd<0) return false;
    unsigned char magic[4096]={0}; ro=readonly(fd);
    ssize_t n=ro?pread(fd,magic,sizeof(magic),0):-1; close(fd); if(n<2048) return false;
    const char *fs=NULL,*options="";
    if(!memcmp(magic+3,"EXFAT   ",8)) fs="exfat";
    else if(!memcmp(magic+54,"FAT",3) || !memcmp(magic+82,"FAT",3)) fs="vfat";
    else if(magic[1080]==0x53 && magic[1081]==0xef) { fs="ext4"; options="noload"; }
    if(!fs || (mkdir(s->root,0700) && errno!=EEXIST)) return false;
    unsigned long flags=MS_RDONLY|MS_NOSUID|MS_NODEV|MS_NOEXEC|MS_NOATIME;
    if(mount(s->device,s->root,fs,flags,options)) return false;
    pthread_mutex_lock(&s->lock); s->snapshot.mounted=true; pthread_mutex_unlock(&s->lock);
    s->root_fd=open(s->root,O_RDONLY|O_DIRECTORY|O_NOFOLLOW|O_CLOEXEC);
    FILE *f=setmntent("/proc/mounts","r"); struct mntent *entry; bool verified=false;
    if(f) { while((entry=getmntent(f))) if(!strcmp(entry->mnt_dir,s->root) && !strcmp(entry->mnt_fsname,s->device) && hasmntopt(entry,"ro")) verified=true; endmntent(f); }
    if(s->root_fd<0 || !verified) {
        if(s->root_fd>=0) close(s->root_fd);
        s->root_fd=-1;
        if(umount(s->root)==0) { pthread_mutex_lock(&s->lock); s->snapshot.mounted=false; pthread_mutex_unlock(&s->lock); }
        return false;
    }
    pthread_mutex_lock(&s->lock); s->snapshot.mounted=true; ++s->snapshot.generation; pthread_mutex_unlock(&s->lock);
    fprintf(stderr,"SD_MOUNT device=%s fs=%s ro=1 block_ro=1\n",s->device,fs); return true;
}
bool sd_catalog_walk(sd_catalog_t *s,int directory,const char *prefix,unsigned depth)
{
    if(depth>64) { pthread_mutex_lock(&s->lock); ++s->snapshot.skipped; pthread_mutex_unlock(&s->lock); return true; }
    int copy=dup(directory); if(copy<0) return false;
    DIR *d=fdopendir(copy); if(!d) { close(copy); return false; }
    bool ok=true; struct dirent *e; unsigned visited=0;
    while(!atomic_load(&s->cancel) && !atomic_load(&s->quit)) {
        if(sd_catalog_snapshot(s).truncated) break;
        if(*s->disk && !(visited++%128) && !present(s)) { ok=false; break; }
        errno=0; e=readdir(d); if(!e) { if(errno) ok=false; break; }
        if(!strcmp(e->d_name,".") || !strcmp(e->d_name,"..")) continue;
        char path[SD_PATH_SIZE];
        if(snprintf(path,sizeof(path),"%s%s%s",prefix,*prefix?"/":"",e->d_name)>=(int)sizeof(path)) {
            pthread_mutex_lock(&s->lock); ++s->snapshot.skipped; pthread_mutex_unlock(&s->lock); continue;
        }
        struct stat st;
        if(fstatat(directory,e->d_name,&st,AT_SYMLINK_NOFOLLOW)) { ok=false; break; }
        if(S_ISDIR(st.st_mode)) {
            int child=openat(directory,e->d_name,O_RDONLY|O_DIRECTORY|O_NOFOLLOW|O_CLOEXEC);
            if(child<0 || !sd_catalog_walk(s,child,path,depth+1)) ok=false;
            if(child>=0) close(child);
            if(!ok) break;
        } else if(S_ISREG(st.st_mode)) {
            const char *ext=strrchr(e->d_name,'.');
            if(!ext) continue;
            sd_media_kind_t kind=SD_AUDIO_FILE;
            if(strcasecmp(ext,".wav") && strcasecmp(ext,".mp3")) {
                static const char *const video[]={".mp4",".m4v",".mkv",".avi",".mov",".webm",".mpg",".mpeg",".vob"};
                size_t i=0;
                while(i<sizeof(video)/sizeof(*video) && strcasecmp(ext,video[i])) ++i;
                if(i==sizeof(video)/sizeof(*video)) continue;
                kind=SD_VIDEO_FILE;
            }
            pthread_mutex_lock(&s->lock);
            if(s->snapshot.count==SD_MAX_FILES) { s->snapshot.truncated=true; pthread_mutex_unlock(&s->lock); break; }
            sd_item_t *item=&s->items[s->snapshot.count++];
            item->kind=kind; strcpy(item->path,path); ++s->snapshot.revision;
            pthread_mutex_unlock(&s->lock);
        }
    }
    closedir(d); return ok;
}
static int compare(const void *a,const void *b)
{
    const char *pa=((const sd_item_t *)a)->path,*pb=((const sd_item_t *)b)->path;
    const char *na=strrchr(pa,'/'),*nb=strrchr(pb,'/');
    int cmp=strcasecmp(na?na+1:pa,nb?nb+1:pb); return cmp?cmp:strcmp(pa,pb);
}
static bool unmount_card(sd_catalog_t *s)
{
    if(atomic_load(&s->leases)) return false;
    if(s->root_fd>=0) { close(s->root_fd); s->root_fd=-1; }
    bool ok=!s->snapshot.mounted || umount(s->root)==0;
    if(ok) { pthread_mutex_lock(&s->lock); s->snapshot.mounted=false; pthread_mutex_unlock(&s->lock); }
    return ok;
}
static void *worker(void *context)
{
    sd_catalog_t *s=context; bool lost=false;
    while(!atomic_load(&s->quit)) {
        if(!atomic_load(&s->enabled)) { pause_ms(100); continue; }
        sd_snapshot_t snap=sd_catalog_snapshot(s);
        if(snap.mounted && !present(s)) {
            if(!lost) { pthread_mutex_lock(&s->lock); ++s->snapshot.generation; s->snapshot.count=0; pthread_mutex_unlock(&s->lock); state(s,SD_ABSENT); lost=true; }
            if(!unmount_card(s)) { pause_ms(100); continue; }
            snap.mounted=false; snap.state=SD_ABSENT;
        }
        bool refresh=atomic_exchange(&s->refresh,false);
        if(!snap.mounted && snap.state==SD_ERROR && *s->disk && !present(s)) { state(s,SD_ABSENT); snap.state=SD_ABSENT; }
        if(!snap.mounted && (snap.state==SD_IDLE || snap.state==SD_ABSENT || refresh)) {
            if(!mount_card(s)) {
                sd_state_t next=*s->disk && present(s)?SD_ERROR:SD_ABSENT;
                if(snap.state!=next) state(s,next);
                pause_ms(500); continue;
            }
            lost=false; refresh=true;
        }
        if(refresh) {
            pthread_mutex_lock(&s->lock);
            bool can_scan=!atomic_load(&s->leases);
            if(can_scan) { s->snapshot.count=0; s->snapshot.skipped=0; s->snapshot.truncated=false; ++s->snapshot.generation; s->snapshot.state=SD_SCANNING; ++s->snapshot.revision; }
            pthread_mutex_unlock(&s->lock);
            if(!can_scan) { pause_ms(250); continue; }
            atomic_store(&s->cancel,false);
            fprintf(stderr,"SD_INDEX state=%u\n",SD_SCANNING);
            (void)lseek(s->root_fd,0,SEEK_SET);
            bool ok=sd_catalog_walk(s,s->root_fd,"",0);
            pthread_mutex_lock(&s->lock); qsort(s->items,s->snapshot.count,sizeof(*s->items),compare); pthread_mutex_unlock(&s->lock);
            state(s,atomic_load(&s->cancel)?SD_CANCELLED:ok?SD_READY:SD_ERROR);
            snap=sd_catalog_snapshot(s); fprintf(stderr,"SD_SCAN_END count=%u skipped=%u truncated=%u\n",snap.count,snap.skipped,snap.truncated);
        }
        pause_ms(250);
    }
    s->safe=unmount_card(s); fprintf(stderr,"SD_STORAGE_CLEANUP safe=%u\n",s->safe); return NULL;
}
bool sd_catalog_init(sd_catalog_t *s)
{
    memset(s,0,sizeof(*s)); s->root_fd=-1; strcpy(s->root,"/run/radio4g-microsd");
    pthread_mutex_init(&s->lock,NULL); atomic_init(&s->quit,false); atomic_init(&s->cancel,false);
    atomic_init(&s->refresh,false); atomic_init(&s->enabled,false); atomic_init(&s->leases,0);
    s->running=pthread_create(&s->thread,NULL,worker,s)==0; return s->running;
}
void sd_catalog_scan(sd_catalog_t *s) { atomic_store(&s->enabled,true); if(!atomic_load(&s->leases)) atomic_store(&s->refresh,true); }
void sd_catalog_cancel(sd_catalog_t *s) { atomic_store(&s->cancel,true); }
sd_snapshot_t sd_catalog_snapshot(sd_catalog_t *s)
{ pthread_mutex_lock(&s->lock); sd_snapshot_t snap=s->snapshot; pthread_mutex_unlock(&s->lock); return snap; }
bool sd_catalog_item(sd_catalog_t *s,unsigned index,char *path,unsigned size)
{
    pthread_mutex_lock(&s->lock); bool ok=index<s->snapshot.count && strlen(s->items[index].path)<size;
    if(ok) strcpy(path,s->items[index].path);
    pthread_mutex_unlock(&s->lock); return ok;
}
bool sd_catalog_snapshot_try(sd_catalog_t *s,sd_snapshot_t *snapshot)
{
    if(pthread_mutex_trylock(&s->lock)) return false;
    *snapshot=s->snapshot;
    pthread_mutex_unlock(&s->lock);
    return true;
}
bool sd_catalog_page_try(sd_catalog_t *s,unsigned first,sd_snapshot_t *snapshot,
                         sd_item_t *items,unsigned capacity)
{
    if(!s || !snapshot || !items || pthread_mutex_trylock(&s->lock)) return false;
    *snapshot=s->snapshot;
    for(unsigned i=0;i<capacity;++i) {
        if(first+i<snapshot->count) items[i]=s->items[first+i];
        else items[i].path[0]=0;
    }
    pthread_mutex_unlock(&s->lock);
    return true;
}
bool sd_catalog_port_snapshot(void *context,sd_snapshot_t *snapshot)
{ return sd_catalog_snapshot_try(context,snapshot); }
bool sd_catalog_port_page(void *context,unsigned first,sd_snapshot_t *snapshot,
                          sd_item_t *items,unsigned capacity)
{ return sd_catalog_page_try(context,first,snapshot,items,capacity); }
int sd_catalog_open(sd_catalog_t *s,unsigned index,unsigned *generation)
{
    char path[SD_PATH_SIZE];
    pthread_mutex_lock(&s->lock);
    bool ok=s->snapshot.mounted && (s->snapshot.state==SD_READY || s->snapshot.state==SD_CANCELLED) && index<s->snapshot.count && !atomic_load(&s->refresh);
    if(ok) { strcpy(path,s->items[index].path); *generation=s->snapshot.generation; atomic_fetch_add(&s->leases,1); }
    pthread_mutex_unlock(&s->lock); if(!ok) return -1;
    /* Walk every component with NOFOLLOW, not just the final filename. */
    int fd=dup(s->root_fd); char *save=NULL,*part=strtok_r(path,"/",&save);
    while(fd>=0 && part) {
        char *next=strtok_r(NULL,"/",&save);
        int child=openat(fd,part,O_RDONLY|O_NOFOLLOW|O_CLOEXEC|(next?O_DIRECTORY:0));
        close(fd); fd=child; part=next;
    }
    struct stat st; if(fd>=0 && (fstat(fd,&st) || !S_ISREG(st.st_mode))) { close(fd); fd=-1; }
    if(fd<0) sd_catalog_release(s);
    return fd;
}
void sd_catalog_release(sd_catalog_t *s) { atomic_fetch_sub(&s->leases,1); }
bool sd_catalog_valid(sd_catalog_t *s,unsigned generation)
{ sd_snapshot_t snap=sd_catalog_snapshot(s); return snap.mounted && snap.generation==generation && snap.state!=SD_ABSENT; }
bool sd_catalog_close(sd_catalog_t *s)
{
    atomic_store(&s->quit,true); atomic_store(&s->cancel,true);
    if(!s->running) return true;
    struct timespec until; clock_gettime(CLOCK_REALTIME,&until); until.tv_sec+=5;
    if(pthread_timedjoin_np(s->thread,NULL,&until)) return false;
    s->running=false; return s->safe;
}
