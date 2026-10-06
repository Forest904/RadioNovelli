#define _POSIX_C_SOURCE 200809L
#include "platform/bounded_command.h"
#include <errno.h>
#include <signal.h>
#include <spawn.h>
#include <sys/wait.h>
#include <time.h>
#include <unistd.h>
extern char **environ;
static volatile sig_atomic_t cancelled;
static void interrupt(int signal) { (void)signal; cancelled=1; }
static unsigned long long milliseconds(void)
{ struct timespec t; clock_gettime(CLOCK_MONOTONIC,&t); return (unsigned long long)t.tv_sec*1000+t.tv_nsec/1000000; }
int bounded_command(unsigned seconds,char *const argv[])
{
    if(!seconds || seconds>10 || !argv || !argv[0]) return 2;
    cancelled=0;
    struct sigaction action={0},old_term,old_int;
    action.sa_handler=interrupt; sigemptyset(&action.sa_mask);
    sigaction(SIGTERM,&action,&old_term); sigaction(SIGINT,&action,&old_int);
    posix_spawnattr_t attributes; posix_spawnattr_init(&attributes);
    posix_spawnattr_setflags(&attributes,POSIX_SPAWN_SETPGROUP);
    posix_spawnattr_setpgroup(&attributes,0);
    pid_t child; int error=posix_spawnp(&child,argv[0],NULL,&attributes,argv,environ);
    posix_spawnattr_destroy(&attributes);
    int result=127;
    if(!error) {
        unsigned long long deadline=milliseconds()+seconds*1000,kill_at=0;
        for(;;) {
            int status=0; pid_t done=waitpid(child,&status,WNOHANG);
            if(done==child) { result=kill_at?124:WIFEXITED(status)?WEXITSTATUS(status):128+WTERMSIG(status); break; }
            if(done<0 && errno!=EINTR) { result=125; break; }
            unsigned long long now=milliseconds();
            if(!kill_at && (cancelled || now>=deadline)) { kill(-child,SIGTERM); kill_at=now+250; }
            if(kill_at && now>=kill_at) {
                kill(-child,SIGKILL);
                /* No blocking wait on a child stuck in uninterruptible IO. */
                if(now>=kill_at+750) { result=124; break; }
            }
            const struct timespec delay={0,10000000}; nanosleep(&delay,NULL);
        }
    }
    sigaction(SIGTERM,&old_term,NULL); sigaction(SIGINT,&old_int,NULL);
    return result;
}
