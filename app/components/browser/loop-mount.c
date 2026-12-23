/* Mount the verified browser image through a read-only autoclearing loop.
 * BusyBox in the r7 initramfs has CONFIG_FEATURE_MOUNT_LOOP=n.
 * Called only by radio4g-browser-runtime after its SHA-256 check.
 */
#define _GNU_SOURCE
#include <errno.h>
#include <fcntl.h>
#include <linux/loop.h>
#include <stdio.h>
#include <string.h>
#include <sys/ioctl.h>
#include <sys/mount.h>
#include <sys/stat.h>
#include <unistd.h>
#include "loop-image.h"

#ifndef ROOT
#define ROOT "/opt/radio4g-browser"
#endif

#ifndef RADIO_BROWSER_EMBEDDED
static int allowed(const char *path)
{
    if(!strcmp(path,"/tmp/radio4g-browser/runtime.squashfs")) return 1;
    const char *prefix="/persist/bundles/p4-";
    size_t n=strlen(prefix);
    if(strncmp(path,prefix,n)) return 0;
    const char *part=path+n;
    for(unsigned i=0;i<16;i++) {
        if(!((part[i]>='0' && part[i]<='9') || (part[i]>='a' && part[i]<='f'))) return 0;
    }
    return !strcmp(part+16,"/browser/runtime.squashfs");
}
#endif

int browser_mount_loop_image(int image,const char *target)
{
    int control=open("/dev/loop-control",O_RDWR|O_CLOEXEC);
    if(control<0) return 125;
    int result=125;
    for(unsigned attempt=0;attempt<8;attempt++) {
        int number=ioctl(control,LOOP_CTL_GET_FREE);
        if(number<0) break;
        char device[64];
        snprintf(device,sizeof(device),"/dev/loop%d",number);
        int loop=open(device,O_RDWR|O_CLOEXEC);
        if(loop<0) break;
        if(ioctl(loop,LOOP_SET_FD,image)==0) {
            struct loop_info64 info={0};
            info.lo_flags=LO_FLAGS_READ_ONLY;
            if(ioctl(loop,LOOP_SET_STATUS64,&info)==0) {
                /* The radio kernel refuses mount while our loop fd is open. */
                close(loop);
                loop=-1;
                if(mount(device,target,"squashfs",MS_RDONLY|MS_NOSUID|MS_NODEV,NULL)==0) {
                    int mounted=open(device,O_RDONLY|O_CLOEXEC);
                    if(mounted>=0) {
                        if(ioctl(mounted,LOOP_GET_STATUS64,&info)==0) {
                            info.lo_flags|=LO_FLAGS_AUTOCLEAR;
                            if(ioctl(mounted,LOOP_SET_STATUS64,&info)==0) result=0;
                        }
                        close(mounted);
                    }
                    if(result) umount(target);
                }
            }
            if(result) {
                if(loop<0) loop=open(device,O_RDWR|O_CLOEXEC);
                if(loop>=0) ioctl(loop,LOOP_CLR_FD);
            }
            if(loop>=0) close(loop);
            break;
        }
        int error=errno;
        close(loop);
        if(error!=EBUSY) break;
    }
    close(control);
    return result;
}

#ifndef RADIO_BROWSER_EMBEDDED
int main(int argc,char **argv)
{
    if(geteuid()!=0 || argc!=2 || !allowed(argv[1])) return 125;
    int image=open(argv[1],O_RDONLY|O_CLOEXEC|O_NOFOLLOW|O_NONBLOCK);
    if(image<0) return 125;
    struct stat identity;
    int result=fstat(image,&identity) || !S_ISREG(identity.st_mode)?125:
        browser_mount_loop_image(image,ROOT);
    close(image);
    return result;
}
#endif
