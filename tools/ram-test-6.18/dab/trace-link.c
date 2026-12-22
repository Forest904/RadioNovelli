/* Explicit diagnostic link instrumentation, never linked by product builders.
 * Link with --wrap for the functions below. One UART reader, no flush/retry
 * added. RX timestamps are read completion, NOT electrical arrival times.
 * Fixed memory, no trace file I/O until normal process exit. */
#define _GNU_SOURCE
#include "src/platform/tuner/t4b_uart.h"
#include "src/platform/linux/board_port.h"
#include "src/core/resources/resources.h"
#include <errno.h>
#include <fcntl.h>
#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/ioctl.h>
#include <time.h>
#include <unistd.h>

enum { CAPACITY=32768, CHUNK=256 };
typedef struct {
    uint64_t ns;
    const char *kind;
    long a,b,c;
    size_t length;
    unsigned char bytes[CHUNK];
} event_t;
static event_t *events;
static unsigned count,dropped;
static int uart_fd=-1;
static const char *output;
static pthread_mutex_t lock=PTHREAD_MUTEX_INITIALIZER;
static pthread_once_t once=PTHREAD_ONCE_INIT;
static _Thread_local bool opening;

static void dump(void) {
    if(!events) return;
    int fd=open(output,O_WRONLY|O_CREAT|O_EXCL|O_CLOEXEC|O_NOFOLLOW,0600);
    if(fd<0) { perror("DAB_TRACE output unavailable"); return; }
    FILE *f=fdopen(fd,"w");
    if(!f) { close(fd); return; }
    fprintf(f,"DAB_TRACE_V1 count=%u dropped=%u clock=CLOCK_MONOTONIC rx=read_completion\n",count,dropped);
    for(unsigned i=0;i<count;i++) {
        event_t *e=&events[i];
        fprintf(f,"ns=%llu kind=%s a=%ld b=%ld c=%ld length=%zu data=",
            (unsigned long long)e->ns,e->kind,e->a,e->b,e->c,e->length);
        for(size_t j=0;j<e->length;j++) fprintf(f,"%02x",e->bytes[j]);
        fputc('\n',f);
    }
    if(fclose(f)) perror("DAB_TRACE incomplete output");
}
static void init(void) {
    output=getenv("RADIO_DAB_LINK_TRACE");
    if(!output || (strncmp(output,"/run/",5) && strncmp(output,"/tmp/",5))) return;
    events=calloc(CAPACITY,sizeof(*events));
    if(events) atexit(dump);
}
static void record(const char *kind,long a,long b,long c,const void *data,size_t n) {
    int saved=errno;
    pthread_once(&once,init);
    if(events) {
        pthread_mutex_lock(&lock);
        do {
            size_t length=n>CHUNK?CHUNK:n;
            if(count==CAPACITY) { ++dropped; break; }
            struct timespec t; clock_gettime(CLOCK_MONOTONIC,&t);
            event_t *e=&events[count++];
            *e=(event_t){.ns=(uint64_t)t.tv_sec*1000000000+t.tv_nsec,
                .kind=kind,.a=a,.b=b,.c=c,.length=length};
            if(length) memcpy(e->bytes,data,length);
            if(!n) break;
            data=(const unsigned char *)data+length; n-=length;
        } while(n);
        pthread_mutex_unlock(&lock);
    }
    errno=saved;
}
bool __real_t4b_uart_open(t4b_uart_t *,const char *);
bool dab_trace_uart_open(t4b_uart_t *u,const char *path) {
    record("OPEN_REQUEST",0,0,0,NULL,0); opening=true;
    bool ok=__real_t4b_uart_open(u,path); opening=false;
    pthread_mutex_lock(&lock); uart_fd=ok?u->fd:-1; pthread_mutex_unlock(&lock);
    record("OPEN_RESULT",u->fd,ok,u->failed,NULL,0); return ok;
}
#ifndef DAB_TRACE_TEST
bool __wrap_t4b_uart_open(t4b_uart_t *u,const char *p) { return dab_trace_uart_open(u,p); }
#endif
static bool tracked(int fd) {
    pthread_mutex_lock(&lock); bool yes=fd==uart_fd; pthread_mutex_unlock(&lock); return yes;
}
ssize_t __real_read(int,void *,size_t);
ssize_t __wrap_read(int fd,void *b,size_t n) {
    ssize_t r=__real_read(fd,b,n);
    if(tracked(fd)) record("RX_READ",fd,r,r<0?errno:0,b,r>0?(size_t)r:0);
    return r;
}
/* Fortified builds may call this instead of read; retain its bounds check. */
ssize_t __real___read_chk(int,void *,size_t,size_t);
ssize_t __wrap___read_chk(int fd,void *b,size_t n,size_t capacity) {
    ssize_t r=__real___read_chk(fd,b,n,capacity);
    if(tracked(fd)) record("RX_READ",fd,r,r<0?errno:0,b,r>0?(size_t)r:0);
    return r;
}
ssize_t __real_write(int,const void *,size_t);
ssize_t __wrap_write(int fd,const void *b,size_t n) {
    ssize_t r=__real_write(fd,b,n);
    if(tracked(fd)) record("TX_WRITE",fd,r,r<0?errno:0,b,r>0?(size_t)r:0);
    return r;
}
int __real_tcflush(int,int);
int __wrap_tcflush(int fd,int selector) {
    int r=__real_tcflush(fd,selector);
    if(opening || tracked(fd)) record("FLUSH",fd,selector,r,NULL,0);
    return r;
}
bool __real_t4b_uart_begin(t4b_uart_t *,const t4b_frame_t *,uint8_t,uint8_t,size_t,size_t,uint32_t,uint32_t);
bool __wrap_t4b_uart_begin(t4b_uart_t *u,const t4b_frame_t *q,uint8_t type,uint8_t msg,
                          size_t min,size_t max,uint32_t now,uint32_t timeout) {
    if(events) { int saved=errno,queued=-1; (void)ioctl(u->fd,FIONREAD,&queued);
        record("RX_QUEUED_BEFORE_BEGIN",u->fd,queued,0,NULL,0); errno=saved; }
    bool r=__real_t4b_uart_begin(u,q,type,msg,min,max,now,timeout);
    record("BEGIN",u->transaction.serial,(q->type<<8)|q->message,r,q->payload,q->length);
    record("EXPECT",(type<<8)|msg,(long)min,(long)max,NULL,0);
    record("DEADLINE",now,timeout,u->transaction.serial,NULL,0);
    return r;
}
void __real_t4b_uart_poll(t4b_uart_t *,uint32_t);
void __wrap_t4b_uart_poll(t4b_uart_t *u,uint32_t now) {
    unsigned before=u->transaction.status;
    __real_t4b_uart_poll(u,now);
    if(before!=u->transaction.status || u->failed)
        record("TRANSACTION",u->transaction.serial,u->transaction.status,u->failed,
               u->transaction.reply.payload,u->transaction.reply.length);
}
void __real_t4b_uart_close(t4b_uart_t *);
void __wrap_t4b_uart_close(t4b_uart_t *u) {
    record("CLOSE_REQUEST",u->fd,0,0,NULL,0); __real_t4b_uart_close(u);
    pthread_mutex_lock(&lock); uart_fd=-1; pthread_mutex_unlock(&lock);
    record("CLOSE_RESULT",u->fd,0,0,NULL,0);
}
bool __real_board_request(board_control_t,unsigned);
bool __wrap_board_request(board_control_t p,unsigned v) {
    record("GPIO_REQUEST",p,v,0,NULL,0);
    bool r=__real_board_request(p,v); record("GPIO_ACCEPTED",p,v,r,NULL,0); return r;
}
bool __real_board_read(board_control_t,unsigned *);
bool __wrap_board_read(board_control_t p,unsigned *v) {
    bool r=__real_board_read(p,v); record("GPIO_READBACK",p,r?*v:0,r,NULL,0); return r;
}
resource_grant_t __real_resources_request(resource_arbiter_t *,resource_service_t,uint64_t,resource_mask_t,bool);
resource_grant_t __wrap_resources_request(resource_arbiter_t *a,resource_service_t s,uint64_t g,resource_mask_t m,bool e) {
    resource_grant_t r=__real_resources_request(a,s,g,m,e);
    record("LEASE_REQUEST_RESULT",s,r.result,0,&r.token,sizeof(r.token)); return r;
}
resource_grant_t __real_resources_retry(resource_arbiter_t *,resource_service_t,uint64_t);
resource_grant_t __wrap_resources_retry(resource_arbiter_t *a,resource_service_t s,uint64_t g) {
    resource_grant_t r=__real_resources_retry(a,s,g);
    record("LEASE_RETRY_RESULT",s,r.result,0,&r.token,sizeof(r.token)); return r;
}
bool __real_resources_release_request(resource_arbiter_t *,resource_service_t,uint64_t);
bool __wrap_resources_release_request(resource_arbiter_t *a,resource_service_t s,uint64_t t) {
    bool r=__real_resources_release_request(a,s,t);
    record("LEASE_RELEASE_REQUEST",s,r,0,&t,sizeof(t)); return r;
}
bool __real_resources_release_confirm(resource_arbiter_t *,resource_service_t,uint64_t);
bool __wrap_resources_release_confirm(resource_arbiter_t *a,resource_service_t s,uint64_t t) {
    bool r=__real_resources_release_confirm(a,s,t);
    record("LEASE_RELEASE_CONFIRM",s,r,0,&t,sizeof(t)); return r;
}
