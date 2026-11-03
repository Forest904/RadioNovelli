#!/usr/bin/env python3
"""Host/ARM tests of the actual MMC diagnostic; no drive is opened."""
from pathlib import Path
import subprocess
import tempfile

source=Path(__file__).resolve().parents[1]/'storage-media/optical-control.c'
harness=r'''
#define main optical_main
#include "SOURCE"
#undef main
#include <assert.h>
#include <stdarg.h>
static int fault, calls, monitoring, statuses, sleeps, opens, closes;
int __wrap_open(const char *path,int flags,...) {
 assert(!strcmp(path,"/dev/sr0") && flags==(O_RDONLY|O_NONBLOCK)); ++opens; return 42;
}
extern __typeof(__wrap_open) __wrap_open64 __attribute__((alias("__wrap_open")));
int __wrap_close(int fd) { assert(fd==42); ++closes; return 0; }
int __wrap_nanosleep(const struct timespec *delay,struct timespec *remain) {
 (void)remain; assert(delay->tv_sec==1 && delay->tv_nsec==0); ++sleeps; return 0;
}
extern __typeof(__wrap_nanosleep) __wrap___nanosleep64 __attribute__((alias("__wrap_nanosleep")));
int __wrap_ioctl(int fd,unsigned long request,...) {
 assert(fd==42);
 if(monitoring && request!=SG_IO) {
  ++statuses;
  assert(request==CDROM_GET_CAPABILITY || request==CDROM_DRIVE_STATUS || request==CDROM_DISC_STATUS);
  return request==CDROM_GET_CAPABILITY?CDC_DRIVE_STATUS:request==CDROM_DRIVE_STATUS?CDS_DISC_OK:CDS_AUDIO;
 }
 assert(request==SG_IO);
 va_list args; va_start(args,request); sg_io_hdr_t *io=va_arg(args,sg_io_hdr_t *); va_end(args);
 assert(io->cmd_len==6 && io->timeout==5000);
 assert(io->cmdp[0]==0 || io->cmdp[0]==0x12);
 assert(io->dxfer_direction==SG_DXFER_NONE || io->dxfer_direction==SG_DXFER_FROM_DEV);
 ++calls;
 if(monitoring) fault=calls==1?5:0;
 if(fault==1) { errno=EIO; return -1; }
 if(fault==2) { io->status=2; io->info=SG_INFO_CHECK; io->sb_len_wr=18;
  io->sbp[0]=0x70; io->sbp[2]=2; io->sbp[12]=0x3a; }
 if(fault==3) io->host_status=3;
 if(fault==4) io->driver_status=8;
 if(fault==5) { io->status=2; io->info=SG_INFO_CHECK; io->sb_len_wr=4;
  io->sbp[0]=0x72; io->sbp[1]=2; io->sbp[2]=4; io->sbp[3]=1; }
 return 0;
}
extern __typeof(__wrap_ioctl) __wrap___ioctl_time64 __attribute__((alias("__wrap_ioctl")));
int main(void) {
 for(fault=0;fault<=5;++fault) {
  assert((mmc_command(42,0,0)==0)==(fault==0));
  assert((mmc_command(42,0x12,96)==0)==(fault==0));
 }
 assert(calls==12);
 monitoring=1; calls=0;
 char *args[]={"optical-control","monitor","/dev/sr0",NULL};
 assert(optical_main(3,args)==1); /* Earlier failure survives later GOOD. */
 assert(calls==21 && statuses==60 && sleeps==19 && opens==1 && closes==1);
 puts("MMC_TEST_PASS status host driver sense ioctl faults; no mutating opcode");
}
'''.replace('SOURCE',str(source))
with tempfile.TemporaryDirectory() as directory:
    root=Path(directory)
    (root/'test.c').write_text(harness)
    for compiler,runner,name in [('gcc',[],'host'),('arm-linux-gnueabihf-gcc',['qemu-arm'],'arm')]:
        exe=root/name
        subprocess.run([compiler,'-O2','-static','-Wall','-Wextra','-Werror',str(root/'test.c'),'-Wl,--wrap=ioctl,--wrap=__ioctl_time64,--wrap=open,--wrap=open64,--wrap=close,--wrap=nanosleep,--wrap=__nanosleep64','-o',str(exe)],check=True)
        result=subprocess.run(runner+[str(exe)],capture_output=True,text=True)
        assert result.returncode==0, result.stdout+result.stderr
        assert 'sense=700002' in result.stdout
        assert 'MMC_SENSE valid=1 key=02 asc=3a ascq=00' in result.stdout
        assert 'MMC_SENSE valid=1 key=02 asc=04 ascq=01' in result.stdout
        print(name,result.stdout.splitlines()[-1])
