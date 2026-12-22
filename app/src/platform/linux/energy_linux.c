#define _POSIX_C_SOURCE 200809L
#include "src/platform/linux/energy_linux.h"
#include <fcntl.h>
#include <linux/i2c.h>
#include <linux/i2c-dev.h>
#include <sys/ioctl.h>
#include <unistd.h>
bool energy_read_register(const char *bus,unsigned address,unsigned reg,unsigned bytes,uint16_t *value)
{
    bool allowed=address==0x64 ?
        ((reg==1 && bytes==1) || ((reg==2 || reg==8 || reg==14) && bytes==2)) :
        ((address==0x40 || address==0x44) && bytes==2 &&
         (reg<=5 || reg==0xfe || reg==0xff));
    if(!bus || !value || !allowed) return false;
    int fd=open(bus,O_RDWR|O_CLOEXEC);
    if(fd<0) return false;
    /* I2C_SLAVE refuses an address already owned by a kernel driver. */
    if(ioctl(fd,I2C_SLAVE,address)<0) { close(fd); return false; }
    unsigned char index=(unsigned char)reg,data[2]={0};
    struct i2c_msg msg[2]={{.addr=address,.len=1,.buf=&index},
        {.addr=address,.flags=I2C_M_RD,.len=bytes,.buf=data}};
    struct i2c_rdwr_ioctl_data op={.msgs=msg,.nmsgs=2};
    int result=ioctl(fd,I2C_RDWR,&op); close(fd);
    if(result!=2) return false;
    *value=bytes==2?(uint16_t)((data[0]<<8)|data[1]):data[0]; return true;
}
