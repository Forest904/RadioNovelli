#include "src/platform/linux/energy_linux.h"
#include <assert.h>
#include <stdarg.h>
#include <linux/i2c.h>
#include <linux/i2c-dev.h>
#include <string.h>
static int opens,closes,transfers,mode;
int __wrap_open(const char *path,int flags,...)
{ (void)flags; assert(!strcmp(path,"fixture")); opens++; return mode==1?-1:17; }
int __wrap_open64(const char *path,int flags,...)
{ return __wrap_open(path,flags); }
int __wrap_close(int fd) { assert(fd==17); closes++; return 0; }
int __wrap_ioctl(int fd,unsigned long request,...)
{
    assert(fd==17);
    va_list ap; va_start(ap,request);
    if(request==I2C_SLAVE) {
        assert(va_arg(ap,unsigned)==0x64); va_end(ap); return mode==2?-1:0;
    }
    assert(request==I2C_RDWR);
    struct i2c_rdwr_ioctl_data *op=va_arg(ap,struct i2c_rdwr_ioctl_data *);
    va_end(ap); transfers++;
    assert(op->nmsgs==2 && op->msgs[0].len==1 && op->msgs[0].buf[0]==8);
    assert(op->msgs[0].flags==0 && op->msgs[1].flags==I2C_M_RD);
    assert(op->msgs[1].len==2 && op->msgs[1].addr==0x64);
    op->msgs[1].buf[0]=0x12; op->msgs[1].buf[1]=0x34;
    return mode==3?1:mode==4?-1:2;
}
extern __typeof(__wrap_ioctl) __wrap___ioctl_time64 __attribute__((alias("__wrap_ioctl")));
int main(void)
{
    uint16_t raw=0xbeef;
    assert(!energy_read_register("fixture",0x63,8,2,&raw));
    assert(!energy_read_register("fixture",0x64,0,1,&raw)); /* no read-clear status */
    assert(!energy_read_register("fixture",0x64,8,1,&raw));
    assert(opens==0);
    for(mode=1;mode<=4;mode++) {
        opens=closes=transfers=0;
        assert(!energy_read_register("fixture",0x64,8,2,&raw));
        assert(raw==0xbeef && opens==1);
        assert(closes==(mode==1?0:1));
        assert(transfers==(mode<=2?0:1));
    }
    mode=0;
    assert(energy_read_register("fixture",0x64,8,2,&raw) && raw==0x1234);
    return 0;
}
