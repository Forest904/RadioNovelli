#define _GNU_SOURCE
#include "src/platform/workers/time_status.h"
#include <assert.h>
#include <errno.h>
#include <linux/rtc.h>
#include <stdarg.h>
#include <stdio.h>
#include <string.h>
static unsigned mode,reads,closes;
FILE *__wrap_fopen(const char *path,const char *mode_string)
{ (void)path; (void)mode_string; errno=ENOENT; return NULL; }
FILE *__wrap_fopen64(const char *path,const char *mode_string)
{ return __wrap_fopen(path,mode_string); }
int __wrap_open(const char *path,int flags,...)
{ (void)flags; assert(!strcmp(path,"/dev/rtc0")); errno=ENOENT; return mode==1?-1:71; }
int __wrap_open64(const char *path,int flags,...)
{ return __wrap_open(path,flags); }
int __wrap_close(int fd) { assert(fd==71); closes++; return 0; }
int __wrap_ioctl(int fd,unsigned long request,...)
{
    assert(fd==71); va_list ap; va_start(ap,request);
    if(request==RTC_VL_READ) {
        unsigned *flags=va_arg(ap,unsigned *); va_end(ap);
        if(mode==2) { errno=ENOTTY; return -1; }
        *flags=mode==3?RTC_VL_DATA_INVALID:0; return 0;
    }
    /* Fail the test if a read ever clears flags or sets the clock. */
    assert(request==RTC_RD_TIME); reads++;
    struct rtc_time *rtc=va_arg(ap,struct rtc_time *); va_end(ap);
    if(mode==4) { errno=EINVAL; return -1; }
    *rtc=(struct rtc_time){.tm_year=126,.tm_mon=10,.tm_mday=6,.tm_hour=12}; return 0;
}
extern __typeof(__wrap_ioctl) __wrap___ioctl_time64 __attribute__((alias("__wrap_ioctl")));
int main(void)
{
    time_status_t s;
    mode=1; time_status_read(&s); assert(!s.rtc_available && !s.rtc_validity_known && !s.trusted);
    assert(!reads && !closes);
    mode=2; time_status_read(&s); assert(s.rtc_available && !s.rtc_validity_known && !s.trusted);
    mode=3; time_status_read(&s); assert(s.rtc_available && s.rtc_validity_known && s.rtc_data_invalid);
    assert(s.rtc_voltage_flags==RTC_VL_DATA_INVALID && strstr(s.source,"perdita"));
    mode=4; time_status_read(&s); assert(!s.rtc_available && !s.trusted);
    mode=0; time_status_read(&s); assert(s.rtc_available && s.rtc_validity_known && !s.rtc_data_invalid);
    assert(!s.trusted && reads==4 && closes==4); return 0;
}
