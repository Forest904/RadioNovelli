#define _GNU_SOURCE
#include "src/services/catalogs/sd_catalog.h"
#include <assert.h>
#include <dirent.h>
#include <errno.h>
#include <fcntl.h>
#include <linux/fs.h>
#include <scsi/sg.h>
#include <mntent.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/ioctl.h>
#include <sys/mount.h>
#include <sys/stat.h>
#include <time.h>
#include <unistd.h>

static char fixture[4096];
static bool medium=true,ro_failure=false,mount_failure=false,umount_failure=false;
static unsigned ro_sets,mounts,unmounts;
static const char *mapped(const char *p,char *buffer)
{
    if(!strncmp(p,"/sys/",5) || !strncmp(p,"/dev/",5) || !strcmp(p,"/proc/mounts") || !strncmp(p,"/run/",5)) {
        int n=snprintf(buffer,8192,"%s%s",fixture,p); assert(n<8192); return buffer;
    }
    return p;
}
static FILE *fake_fopen(const char *p,const char *mode) { char b[8192]; return fopen(mapped(p,b),mode); }
static DIR *fake_opendir(const char *p) { char b[8192]; return opendir(mapped(p,b)); }
static char *fake_realpath(const char *p,char *out) { char b[8192]; return realpath(mapped(p,b),out); }
static int fake_access(const char *p,int mode) { char b[8192]; return access(mapped(p,b),mode); }
static int fake_mkdir(const char *p,mode_t mode) { char b[8192]; return mkdir(mapped(p,b),mode); }
static int fake_open(const char *p,int flags,...)
{
    char b[8192];
    if(!strncmp(p,"/dev/",5)) assert((flags&O_ACCMODE)==O_RDONLY && strncmp(p,"/dev/mmc",8));
    return open(mapped(p,b),flags,0600);
}
static FILE *fake_setmntent(const char *p,const char *mode) { char b[8192]; return setmntent(mapped(p,b),mode); }
static int fake_ioctl(int fd,unsigned long request,...)
{
    (void)fd; va_list ap; va_start(ap,request); void *arg=va_arg(ap,void *); va_end(ap);
    if(request==BLKROSET) { assert(*(int *)arg==1); ++ro_sets; return ro_failure?-1:0; }
    if(request==BLKROGET) { *(int *)arg=1; return 0; }
    if(request==BLKGETSIZE64) { *(uint64_t *)arg=64021856256ULL; return 0; }
    if(request==SG_IO) { sg_io_hdr_t *io=arg; assert(io->cmdp[0]==0 && io->dxfer_direction==SG_DXFER_NONE); io->info=medium?SG_INFO_OK:SG_INFO_CHECK; return 0; }
    assert(0); return -1;
}
static int fake_mount(const char *dev,const char *root,const char *fs,unsigned long flags,const void *options)
{
    assert(!strcmp(dev,"/dev/sdc1") && !strcmp(root,"/run/radio4g-microsd"));
    assert(flags==(MS_RDONLY|MS_NOSUID|MS_NODEV|MS_NOEXEC|MS_NOATIME));
    assert(ro_sets>=2);
    assert((!strcmp(fs,"exfat") && !strcmp(options,"")) || (!strcmp(fs,"ext4") && !strcmp(options,"noload")));
    if(mount_failure) return -1;
    FILE *f=fake_fopen("/proc/mounts","w"); assert(f);
    fprintf(f,"/dev/sdc1 /run/radio4g-microsd %s ro,nosuid,nodev,noexec,noatime 0 0\n",fs); fclose(f); ++mounts; return 0;
}
static int fake_umount(const char *root)
{
    assert(!strcmp(root,"/run/radio4g-microsd"));
    if(umount_failure) return -1;
    FILE *f=fake_fopen("/proc/mounts","w"); assert(f); fclose(f); ++unmounts; return 0;
}
#define fopen fake_fopen
#define opendir fake_opendir
#define realpath fake_realpath
#define access fake_access
#define open fake_open
#define mkdir fake_mkdir
#define setmntent fake_setmntent
#define ioctl fake_ioctl
#define mount fake_mount
#define umount fake_umount
#include "src/services/catalogs/sd_catalog.c"
#undef fopen
#undef opendir
#undef realpath
#undef access
#undef open
#undef mkdir
#undef setmntent
#undef ioctl
#undef mount
#undef umount
static void directories(const char *relative)
{
    char path[8192]; snprintf(path,sizeof(path),"%s/%s",fixture,relative);
    for(char *p=path+1;*p;++p) if(*p=='/') { *p=0; assert(!mkdir(path,0700) || errno==EEXIST); *p='/'; }
    assert(!mkdir(path,0700) || errno==EEXIST);
}
static void put(const char *path,const void *data,size_t size)
{ FILE *f=fake_fopen(path,"wb"); assert(f); assert(fwrite(data,1,size,f)==size); fclose(f); }
int main(void)
{
    strcpy(fixture,"/tmp/radio-sd-storage-XXXXXX"); assert(mkdtemp(fixture));
    const char *usb="sys/devices/platform/2184200.usb/ci_hdrc.1/usb2/2-1";
    char path[8192],disk[4096],target[8192];
    snprintf(disk,sizeof(disk),"%s/2-1.4/2-1.4:1.0/host0/target0/block/sdc",usb);
    snprintf(path,sizeof(path),"%s/sdc1",disk); directories(path);
    directories("sys/class/block"); directories("dev"); directories("proc"); directories("run");
    snprintf(target,sizeof(target),"%s/%s",fixture,disk);
    char link[8192]; snprintf(link,sizeof(link),"%s/sys/class/block/sdc",fixture); assert(!symlink(target,link));
    put("/sys/class/block/sdc/removable","1\n",2); put("/sys/class/block/sdc/sdc1/partition","1\n",2);
    snprintf(path,sizeof(path),"/%s/idVendor",usb); put(path,"0424\n",5);
    snprintf(path,sizeof(path),"/%s/idProduct",usb); put(path,"2514\n",5);
    snprintf(path,sizeof(path),"/%s/2-1.4/idVendor",usb); put(path,"0424\n",5);
    snprintf(path,sizeof(path),"/%s/2-1.4/idProduct",usb); put(path,"2240\n",5);
    unsigned char magic[4096]={0}; memcpy(magic+3,"EXFAT   ",8);
    put("/dev/sdc",magic,sizeof(magic)); put("/dev/sdc1",magic,sizeof(magic)); put("/proc/mounts","",0);
    static sd_catalog_t s; pthread_mutex_init(&s.lock,NULL); s.root_fd=-1; strcpy(s.root,"/run/radio4g-microsd");
    assert(identify(&s) && !strcmp(s.disk,"/dev/sdc")); assert(present(&s));
    medium=false; assert(!present(&s)); medium=true; /* cached capacity is still nonzero */
    ro_failure=true; assert(!mount_card(&s) && !mounts); ro_failure=false;
    mount_failure=true; assert(!mount_card(&s) && !mounts); mount_failure=false;
    assert(mount_card(&s) && s.snapshot.mounted && mounts==1);
    atomic_store(&s.leases,1); assert(!unmount_card(&s)); atomic_store(&s.leases,0);
    umount_failure=true; assert(!unmount_card(&s) && s.snapshot.mounted); umount_failure=false;
    assert(unmount_card(&s) && !s.snapshot.mounted);
    memset(magic,0,sizeof(magic)); magic[1080]=0x53; magic[1081]=0xef; put("/dev/sdc1",magic,sizeof(magic));
    assert(mount_card(&s)); assert(unmount_card(&s));
    const char *existing="/dev/sdc1 /elsewhere exfat rw 0 0\n";
    put("/proc/mounts",existing,strlen(existing)); assert(!mount_card(&s)); put("/proc/mounts","",0);
    snprintf(path,sizeof(path),"%s/sdc2",disk); directories(path); put("/sys/class/block/sdc/sdc2/partition","2\n",2);
    assert(!mount_card(&s));
    snprintf(path,sizeof(path),"/%s/2-1.4/idProduct",usb); put(path,"0000\n",5); assert(!identify(&s));
    assert(mounts==2 && unmounts==2);
    printf("SD_STORAGE_PASS: topology, no MMC, TUR removal, readonly before metadata, exFAT, ext noload, ambiguous partitions, mount errors, leases, cleanup; fixture=%s\n",fixture);
    /* Harness fixture is removed by the test runner, never a real device. */
}
