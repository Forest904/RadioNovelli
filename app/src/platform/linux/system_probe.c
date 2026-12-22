#define _POSIX_C_SOURCE 200809L
#include "src/platform/linux/energy_linux.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <fcntl.h>
#include <linux/videodev2.h>
#include <linux/cdrom.h>
#include <sys/ioctl.h>
#include <unistd.h>
static int camera_capabilities(const char *path)
{
    if(strncmp(path,"/dev/video",10) || !path[10] || strspn(path+10,"0123456789")!=strlen(path+10)) return 2;
    int fd=open(path,O_RDONLY|O_NONBLOCK|O_CLOEXEC);
    if(fd<0) return 1;
    struct v4l2_capability cap={0};
    if(ioctl(fd,VIDIOC_QUERYCAP,&cap)<0) { close(fd); return 1; }
    printf("CAMERA_CAPS capabilities=%u device_caps=%u acquisition_verified=0\n",cap.capabilities,cap.device_caps);
    for(unsigned i=0;i<64;i++) {
        struct v4l2_fmtdesc fmt={.index=i,.type=V4L2_BUF_TYPE_VIDEO_CAPTURE};
        if(ioctl(fd,VIDIOC_ENUM_FMT,&fmt)<0) break;
        printf("CAMERA_FORMAT index=%u fourcc=%u acquisition_verified=0\n",i,fmt.pixelformat);
        for(unsigned j=0;j<128;j++) {
            struct v4l2_frmsizeenum size={.index=j,.pixel_format=fmt.pixelformat};
            if(ioctl(fd,VIDIOC_ENUM_FRAMESIZES,&size)<0) break;
            if(size.type==V4L2_FRMSIZE_TYPE_DISCRETE)
                printf("CAMERA_SIZE fourcc=%u width=%u height=%u acquisition_verified=0\n",fmt.pixelformat,size.discrete.width,size.discrete.height);
            else {
                printf("CAMERA_SIZE_RANGE fourcc=%u min_width=%u max_width=%u min_height=%u max_height=%u acquisition_verified=0\n",
                    fmt.pixelformat,size.stepwise.min_width,size.stepwise.max_width,size.stepwise.min_height,size.stepwise.max_height);
                break;
            }
        }
    }
    close(fd); return 0;
}
static int optical_capabilities(const char *path)
{
    if(strncmp(path,"/dev/sr",7) || !path[7] || strspn(path+7,"0123456789")!=strlen(path+7)) return 2;
    int fd=open(path,O_RDONLY|O_NONBLOCK|O_CLOEXEC);
    if(fd<0) return 1;
    int caps=ioctl(fd,CDROM_GET_CAPABILITY,0); close(fd);
    if(caps<0) return 1;
    printf("OPTICAL_CAPS mask=%u dvd_advertised=%u media_read_verified=0 video_verified=0\n",
        (unsigned)caps,(caps&CDC_DVD)!=0); return 0;
}
/* No default device, no scanning and no register-value writes. Launch explicitly. */
int main(int argc,char **argv)
{
    if(argc==2 && !strcmp(argv[1],"--contract")) {
        puts("{\"schema\":1,\"energy_read\":true,\"camera_enumeration\":true,\"optical_capabilities\":true,\"poweroff_qualified\":false,\"backlight_off_qualified\":false,\"battery_calibrated\":false,\"rtc_retention_qualified\":false}");
        return 0;
    }
    if(argc==3 && !strcmp(argv[1],"--camera-capabilities")) return camera_capabilities(argv[2]);
    if(argc==3 && !strcmp(argv[1],"--optical-capabilities")) return optical_capabilities(argv[2]);
    if(argc!=4 || strcmp(argv[1],"--read-energy") || strncmp(argv[2],"/dev/i2c-",9)) {
        fprintf(stderr,"usage: radio4g-system-probe --read-energy /dev/i2c-N 0x40|0x44|0x64\n");
        return 2;
    }
    if(!argv[2][9] || strspn(argv[2]+9,"0123456789")!=strlen(argv[2]+9)) return 2;
    char *end; unsigned long addr=strtoul(argv[3],&end,0);
    if(*end || (addr!=0x40 && addr!=0x44 && addr!=0x64)) return 2;
    const unsigned ina[]={0,1,2,3,4,5,0xfe,0xff},ltc[]={1,2,8,14};
    const unsigned *regs=addr==0x64?ltc:ina;
    unsigned count=addr==0x64?4:8; bool good=true;
    for(unsigned i=0;i<count;i++) {
        uint16_t raw=0; unsigned bytes=addr==0x64 && regs[i]==1?1:2;
        struct timespec t; clock_gettime(CLOCK_MONOTONIC,&t);
        uint64_t now=(uint64_t)t.tv_sec*1000+t.tv_nsec/1000000;
        bool ok=energy_read_register(argv[2],(unsigned)addr,regs[i],bytes,&raw);
        printf("{\"schema\":1,\"address\":%lu,\"register\":%u,\"raw\":%u,\"mono_ms\":%llu,\"read_ok\":%s,\"calibration_id\":0,\"qualified\":false}\n",
            addr,regs[i],raw,(unsigned long long)now,ok?"true":"false");
        if(ok && ((addr!=0x64 && regs[i]==2) || (addr==0x64 && regs[i]==8))) {
            energy_channel_t channel=addr==0x64?ENERGY_LTC_VOLTAGE_UV:ENERGY_INA_BUS_UV;
            energy_sample_t sample=energy_convert(channel,raw,now,NULL);
            printf("{\"schema\":1,\"address\":%lu,\"register\":%u,\"raw\":%u,\"value\":%lld,\"unit\":\"uV\",\"mono_ms\":%llu,\"validity\":\"uncalibrated\",\"calibration_id\":0}\n",
                addr,regs[i],raw,(long long)sample.value,(unsigned long long)now);
        }
        if(!ok) good=false;
    }
    return good?0:1;
}
