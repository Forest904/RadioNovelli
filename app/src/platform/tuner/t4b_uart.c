#define _DEFAULT_SOURCE
#include "src/platform/tuner/t4b_uart.h"
#include <errno.h>
#include <fcntl.h>
#include <string.h>
#include <sys/file.h>
#include <sys/ioctl.h>
#include <termios.h>
#include <unistd.h>
static void observe(t4b_uart_t *u,const char *kind,long a,long b,long c,const void *p,size_t n)
{
    if(u->transaction.observer) u->transaction.observer(u->transaction.observer_context,kind,a,b,c,p,n);
}
void t4b_uart_cancel(t4b_uart_t *u)
{
    observe(u,"CANCEL_FLUSH",u->transaction.serial,u->transaction.status,u->sent,NULL,0);
    /* Once bytes reached the tuner, flushing the host cannot undo them.
     * Require owner-controlled tuner reset/reopen before issuing new work. */
    if(u->transaction.status==T4B_WAITING && u->sent) u->failed=true;
    u->length=u->sent=0;
    t4b_cancel(&u->transaction);
    if(u->fd>=0 && tcflush(u->fd,TCIOFLUSH)<0) u->failed=true;
}
void t4b_uart_close(t4b_uart_t *u)
{
    observe(u,"UART_CLOSE_BEGIN",u->fd,u->failed,u->exclusive,NULL,0);
    if(u->fd>=0) {
        if(u->exclusive) (void)ioctl(u->fd,TIOCNXCL);
        close(u->fd);
    }
    u->fd=-1; u->exclusive=u->configured=false; u->length=u->sent=0;
    t4b_cancel(&u->transaction);
    observe(u,"UART_CLOSE_END",u->fd,u->failed,0,NULL,0);
}
bool t4b_uart_acquire(t4b_uart_t *u,const char *path)
{
    memset(u,0,sizeof(*u));
    u->fd=open(path,O_RDWR|O_NOCTTY|O_NONBLOCK|O_CLOEXEC);
    if(u->fd<0) { u->failed=true; return false; }
    /* TIOCEXCL alone permits CAP_SYS_ADMIN and two opens racing before
     * the ioctl. Serialize cooperating owners before termios or flush;
     * the kernel releases flock on close/crash, without a stale lockfile.
     * Non-cooperating privileged diagnostics still require preflight. */
    if(flock(u->fd,LOCK_EX|LOCK_NB)<0) goto fail;
    if(ioctl(u->fd,TIOCEXCL)<0) goto fail;
    u->exclusive=true;
    return true;
fail:
    u->failed=true; t4b_uart_close(u); return false;
}
bool t4b_uart_configure(t4b_uart_t *u)
{
    if(u->fd<0 || u->failed || !u->exclusive ||
       u->transaction.status==T4B_WAITING) return false;
    struct termios settings;
    if(tcgetattr(u->fd,&settings)<0) goto fail;
    cfmakeraw(&settings);
    if(cfsetispeed(&settings,B115200)<0 || cfsetospeed(&settings,B115200)<0) goto fail;
    settings.c_cflag=(settings.c_cflag&~(CRTSCTS|CSTOPB|PARENB|CSIZE))|CLOCAL|CREAD|CS8;
    settings.c_cc[VMIN]=0; settings.c_cc[VTIME]=0;
    if(tcsetattr(u->fd,TCSANOW,&settings)<0 || tcflush(u->fd,TCIOFLUSH)<0) goto fail;
    u->configured=true;
    return true;
fail:
    /* Caller may already own GPIOs: keep the lease until its cleanup. */
    u->failed=true; return false;
}
bool t4b_uart_open(t4b_uart_t *u,const char *path)
{
    if(!t4b_uart_acquire(u,path)) return false;
    if(t4b_uart_configure(u)) return true;
    t4b_uart_close(u); return false;
}
bool t4b_uart_begin(t4b_uart_t *u,const t4b_frame_t *command,
                    uint8_t type,uint8_t message,size_t minimum,size_t maximum,
                    uint32_t now,uint32_t timeout)
{
    if(u->failed || u->fd<0 || !u->configured || u->transaction.status==T4B_WAITING) return false;
    size_t n=t4b_begin(&u->transaction,command,type,message,minimum,maximum,
                       now,timeout,u->output,sizeof(u->output));
    if(!n) return false;
    u->length=n; u->sent=0;
    observe(u,"COMMAND",u->transaction.serial,timeout,now,u->output,n);
    observe(u,"EXPECT",type,message,u->transaction.serial,NULL,0);
    observe(u,"EXPECT_LENGTH",minimum,maximum,0,NULL,0);
    return true;
}
void t4b_uart_poll(t4b_uart_t *u,uint32_t now)
{
    if(u->failed || u->fd<0) return;
    t4b_tick(&u->transaction,now);
    if(u->transaction.status==T4B_TIMEOUT) {
        observe(u,"TIMEOUT_FLUSH",u->transaction.serial,u->sent,u->length,NULL,0);
        u->failed=true; /* Partial transmission or late reply requires resynchronization. */
        u->length=u->sent=0;
        (void)tcflush(u->fd,TCIOFLUSH);
        return;
    }
    if(u->transaction.status!=T4B_WAITING) return;
    if(u->sent<u->length) {
        ssize_t n=write(u->fd,u->output+u->sent,u->length-u->sent);
        int error=n<0?errno:0;
        observe(u,"TX_WRITE",n,error,u->transaction.serial,u->output+u->sent,n>0?(size_t)n:0);
        if(n>0) u->sent+=(size_t)n;
        else if(n<0 && errno!=EAGAIN && errno!=EWOULDBLOCK && errno!=EINTR) u->failed=true;
        if(u->failed || u->sent<u->length) return;
    }
    for(unsigned i=0;i<4 && u->transaction.status==T4B_WAITING;++i) {
        uint8_t bytes[256]; ssize_t n=read(u->fd,bytes,sizeof(bytes));
        int error=n<0?errno:0;
        if(n>0 || (n<0 && error!=EAGAIN && error!=EWOULDBLOCK && error!=EINTR))
            observe(u,"RX_READ",n,error,u->transaction.serial,bytes,n>0?(size_t)n:0);
        if(n>0) t4b_receive(&u->transaction,bytes,(size_t)n,now);
        else {
            if(n<0 && errno!=EAGAIN && errno!=EWOULDBLOCK && errno!=EINTR) u->failed=true;
            break;
        }
    }
}
