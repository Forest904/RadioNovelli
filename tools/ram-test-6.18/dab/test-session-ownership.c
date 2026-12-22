/* Real Linux PTYs/syscalls. Wrapping open only synchronizes two successful
 * opens BEFORE either caller claims exclusivity; it does not fake ioctl. */
#define _GNU_SOURCE
#include "src/platform/tuner/t4b_uart.h"
#include "src/platform/tuner/fm_scan.h"
#include "src/platform/tuner/fm_linux.h"
#include "src/platform/linux/board_port.h"
#include <assert.h>
#include <errno.h>
#include <fcntl.h>
#include <pthread.h>
#include <pty.h>
#include <stdarg.h>
#include <stdio.h>
#include <string.h>
#include <sys/ioctl.h>
#include <sys/stat.h>
#include <sys/wait.h>
#include <termios.h>
#include <signal.h>
#include <unistd.h>

static char path[128];
static pthread_barrier_t barrier;
static bool race;
static unsigned gpio_writes,mixer_writes,cleanup_intrusions;
static bool probe_cleanup;
static bool fail_configuration;
static unsigned configuration_failures;
static unsigned levels[BOARD_CONTROL_COUNT];
int __real_tcgetattr(int,struct termios *);
int __wrap_tcgetattr(int fd,struct termios *settings)
{
    if(fail_configuration) { ++configuration_failures; errno=EIO; return -1; }
    return __real_tcgetattr(fd,settings);
}
int __real_open(const char *,int,...);
int __wrap_open(const char *p,int flags,...)
{
    int fd;
    if(flags&O_CREAT) {
        va_list args; va_start(args,flags); mode_t mode=va_arg(args,int); va_end(args);
        fd=__real_open(p,flags,mode);
    } else fd=__real_open(p,flags);
    if(race && !strcmp(p,path)) {
        assert(fd>=0);
        int r=pthread_barrier_wait(&barrier);
        assert(!r || r==PTHREAD_BARRIER_SERIAL_THREAD);
    }
    return fd;
}
bool __real_t4b_uart_open(t4b_uart_t *,const char *);
bool __wrap_t4b_uart_open(t4b_uart_t *u,const char *p)
{ return __real_t4b_uart_open(u,!strcmp(p,"/dev/ttymxc4")?path:p); }
bool __real_t4b_uart_acquire(t4b_uart_t *,const char *);
bool __wrap_t4b_uart_acquire(t4b_uart_t *u,const char *p)
{ return __real_t4b_uart_acquire(u,!strcmp(p,"/dev/ttymxc4")?path:p); }
bool board_read(board_control_t p,unsigned *v)
{ *v=levels[p]; return true; }
bool board_request(board_control_t p,unsigned v)
{
    levels[p]=v; ++gpio_writes;
    if(probe_cleanup && p>=BOARD_TUNER_ENABLE && p<=BOARD_TUNER_RESET) {
        t4b_uart_t other;
        if(t4b_uart_open(&other,path)) ++cleanup_intrusions;
        t4b_uart_close(&other);
    }
    return true;
}
bool fm_codec_initialize(void) { ++mixer_writes; return true; }
bool fm_mixer_open(fm_mixer_t *m) { ++mixer_writes; m->handle=(struct mixer *)m; return true; }
void fm_mixer_close(fm_mixer_t *m) { m->handle=NULL; }
bool fm_mixer_route(fm_mixer_t *m,bool enabled) { (void)m; (void)enabled; ++mixer_writes; return true; }
bool fm_mixer_volume(fm_mixer_t *m,unsigned volume,bool muted)
{ (void)m; (void)volume; (void)muted; ++mixer_writes; return true; }
typedef struct { t4b_uart_t uart; bool opened; } contender_t;
static void *open_contender(void *p)
{
    contender_t *c=p; c->opened=t4b_uart_open(&c->uart,path); return NULL;
}
int main(int argc,char **argv)
{
    assert(argc==2); alarm(10);
    int master,slave; assert(!openpty(&master,&slave,path,NULL,NULL));
    close(slave);
    int failure=0;
    if(!strcmp(argv[1],"race")) {
        contender_t c[2]={0}; pthread_t threads[2];
        assert(!pthread_barrier_init(&barrier,NULL,2)); race=true;
        for(unsigned i=0;i<2;i++) assert(!pthread_create(&threads[i],NULL,open_contender,&c[i]));
        for(unsigned i=0;i<2;i++) assert(!pthread_join(threads[i],NULL));
        race=false;
        unsigned owners=c[0].opened+c[1].opened;
        printf("owners=%u expected=1 uid=%u\n",owners,(unsigned)getuid());
        failure=owners!=1;
        for(unsigned i=0;i<2;i++) t4b_uart_close(&c[i].uart);
        pthread_barrier_destroy(&barrier);
    } else if(!strcmp(argv[1],"privileged")) {
        assert(geteuid()==0);
        t4b_uart_t owner,other;
        assert(t4b_uart_open(&owner,path));
        bool opened=t4b_uart_open(&other,path);
        t4b_uart_close(&other);
        /* QEMU user does not implement ARM TIOCGEXCL. Observe the actual
         * permission instead: world-readable PTY, child drops all uid-root
         * privileges, plain open must fail EBUSY, not EACCES or flock. */
        assert(!fchmod(owner.fd,0666));
        pid_t child=fork(); assert(child>=0);
        if(!child) {
            assert(!setuid(65534));
            int fd=open(path,O_RDWR|O_NOCTTY|O_NONBLOCK);
            _exit(fd<0 && errno==EBUSY?0:1);
        }
        int status; assert(waitpid(child,&status,0)==child && WIFEXITED(status));
        int exclusive=WEXITSTATUS(status)==0;
        printf("second_open=%u exclusive_after_rejected_close=%d expected=0,1\n",opened,exclusive);
        failure=opened || !exclusive;
        t4b_uart_close(&owner);
        assert(t4b_uart_open(&other,path)); /* release must allow a new owner */
        t4b_uart_close(&other);
    } else if(!strcmp(argv[1],"denied-worker")) {
        assert(geteuid()!=0); /* TIOCEXCL denies this open on the baseline. */
        t4b_uart_t owner; assert(t4b_uart_open(&owner,path));
        levels[BOARD_AMP_FAULT]=1; levels[BOARD_TUNER_POWER]=1; levels[BOARD_TUNER_RESET]=1;
        fm_scan_t scan; fm_scan_init(&scan); scan.mode=2;
        assert(fm_scan_start(&scan));
        while(scan.running) { fm_scan_poll(&scan); usleep(1000); }
        assert(scan.done && scan.failed && !scan.complete && scan.released);
        printf("denied_worker_gpio_writes=%u owner_power=%u expected=0,1\n",gpio_writes,levels[BOARD_TUNER_POWER]);
        failure=gpio_writes || levels[BOARD_TUNER_POWER]!=1;
        t4b_uart_close(&owner);
    } else if(!strcmp(argv[1],"denied-player")) {
        t4b_uart_t owner; assert(t4b_uart_open(&owner,path));
        levels[BOARD_AMP_FAULT]=1; levels[BOARD_TUNER_POWER]=1; levels[BOARD_TUNER_RESET]=1;
        fm_linux_t player; fm_linux_init(&player); assert(fm_linux_start(&player,94200));
        for(unsigned now=0;now<16000;++now) fm_linux_poll(&player,now);
        assert(player.sequence.status==FM_SEQUENCE_ERROR || player.sequence.status==FM_SEQUENCE_FAULT);
        printf("denied_player_gpio=%u mixer=%u owner_power=%u expected=0,0,1\n",gpio_writes,mixer_writes,levels[BOARD_TUNER_POWER]);
        failure=gpio_writes || mixer_writes || levels[BOARD_TUNER_POWER]!=1;
        t4b_uart_close(&owner);
    } else if(!strcmp(argv[1],"player-release")) {
        fm_linux_t player; fm_linux_init(&player);
        assert(t4b_uart_open(&player.uart,path));
        levels[BOARD_AMP_FAULT]=1; levels[BOARD_TUNER_POWER]=1;
        fm_linux_stop(&player); probe_cleanup=true;
        /* No peer: Stop times out. Cleanup must still keep ownership until
         * GPIO readbacks finish, then release even on this protocol error. */
        for(unsigned now=0;now<8000;++now) fm_linux_poll(&player,now);
        probe_cleanup=false;
        assert(player.uart.fd<0 && !levels[BOARD_TUNER_POWER]);
        t4b_uart_t next; assert(t4b_uart_open(&next,path)); t4b_uart_close(&next);
        printf("player_cleanup_intrusions=%u expected=0\n",cleanup_intrusions);
        failure=cleanup_intrusions!=0;
    } else if(!strcmp(argv[1],"cancel-reserved") || !strcmp(argv[1],"configure-failure")) {
        bool inject=!strcmp(argv[1],"configure-failure");
        levels[BOARD_AMP_FAULT]=1;
        fm_linux_t player; fm_linux_init(&player); assert(fm_linux_start(&player,94200));
        fm_linux_poll(&player,0); /* Acquired before first GPIO; not configured. */
        assert(player.uart.fd>=0 && !player.uart.configured);
        if(inject) fail_configuration=true;
        else fm_linux_stop(&player);
        probe_cleanup=true;
        for(unsigned now=1;now<16000;now++) fm_linux_poll(&player,now);
        probe_cleanup=fail_configuration=false;
        assert(player.uart.fd<0 && !levels[BOARD_TUNER_POWER]);
        assert(player.sequence.status==(inject?FM_SEQUENCE_ERROR:FM_SEQUENCE_STOPPED));
        assert(configuration_failures==(unsigned)inject);
        assert(!fcntl(master,F_SETFL,O_NONBLOCK));
        char byte; assert(read(master,&byte,1)<0); /* No protocol before configuration. */
        t4b_uart_t next; assert(t4b_uart_open(&next,path)); t4b_uart_close(&next);
        printf("reserved_cleanup_intrusions=%u configuration_failures=%u expected=0,%u\n",
               cleanup_intrusions,configuration_failures,(unsigned)inject);
        failure=cleanup_intrusions!=0;
    } else if(!strcmp(argv[1],"late-session")) {
        t4b_uart_t first,second;
        t4b_frame_t reset={.type=0,.message=1,.length=1,.payload={0}};
        unsigned char old_tx[8],new_tx[8];
        assert(t4b_uart_open(&first,path));
        assert(t4b_uart_begin(&first,&reset,0,1,0,0,0,100));
        t4b_uart_poll(&first,1); assert(read(master,old_tx,8)==8);
        t4b_uart_poll(&first,100); assert(first.failed);
        t4b_uart_close(&first);
        assert(t4b_uart_open(&second,path));
        assert(t4b_uart_begin(&second,&reset,0,1,0,0,200,100));
        t4b_uart_poll(&second,201); assert(read(master,new_tx,8)==8);
        assert(!memcmp(old_tx,new_tx,8));
        /* Reply to the FIRST session, delayed past the second open/flush/TX. */
        unsigned char old_reply[]={0xfe,0,1,old_tx[3],0,0,0xfd};
        assert(write(master,old_reply,7)==7);
        for(unsigned now=202;now<290 && second.transaction.status==T4B_WAITING;now++) {
            usleep(1000); t4b_uart_poll(&second,now);
        }
        assert(second.transaction.status==T4B_DONE);
        puts("KNOWN LIMIT: old session reply accepted after reopen; host lease is not wire epoch");
        t4b_uart_close(&second);
    } else if(!strcmp(argv[1],"crash")) {
        assert(geteuid()==0);
        int ready[2]; assert(!pipe(ready));
        pid_t child=fork(); assert(child>=0);
        if(!child) {
            close(ready[0]); t4b_uart_t owner; assert(t4b_uart_open(&owner,path));
            assert(write(ready[1],"1",1)==1); for(;;) pause();
        }
        close(ready[1]); char byte; assert(read(ready[0],&byte,1)==1); close(ready[0]);
        t4b_uart_t other; bool intruded=t4b_uart_open(&other,path); t4b_uart_close(&other);
        assert(!kill(child,SIGKILL)); int status; assert(waitpid(child,&status,0)==child);
        assert(WIFSIGNALED(status));
        bool reopened=t4b_uart_open(&other,path); t4b_uart_close(&other);
        printf("crash intruded=%u reopened=%u expected=0,1 (not hardware cleanup)\n",intruded,reopened);
        failure=intruded || !reopened;
    } else assert(0);
    close(master);
    puts(failure?"FAIL ownership isolation":"PASS ownership isolation (no RF claim)");
    return failure;
}
