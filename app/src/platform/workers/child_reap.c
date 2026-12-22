#define _POSIX_C_SOURCE 200809L
#include "src/platform/workers/child_reap.h"
#include <errno.h>
#include <signal.h>
#include <sys/wait.h>
#include <time.h>

static uint64_t now_ms(void)
{
    struct timespec t;
    clock_gettime(CLOCK_MONOTONIC,&t);
    return (uint64_t)t.tv_sec*1000+(uint64_t)t.tv_nsec/1000000;
}
static bool observed(pid_t pid)
{
    int status;
    pid_t r;
    do { r=waitpid(pid,&status,WNOHANG); } while(r<0 && errno==EINTR);
    return r==pid || (r<0 && errno==ECHILD);
}
static bool group_gone(pid_t leader)
{
    return kill(-leader,0)<0 && errno==ESRCH;
}
static bool finished(pid_t leader,bool process_group)
{
    return observed(leader) && (!process_group || group_gone(leader));
}
bool child_reap(pid_t *pid,bool process_group,uint32_t term_ms,uint32_t kill_ms)
{
    if(!pid || *pid<=0) return true;
    pid_t leader=*pid;
    if(finished(leader,process_group)) { *pid=0; return true; }
    pid_t target=process_group?-leader:leader;
    if(kill(target,SIGTERM)<0 && errno!=ESRCH) return false;
    uint64_t until=now_ms()+term_ms;
    while(now_ms()<until) {
        if(finished(leader,process_group)) { *pid=0; return true; }
        const struct timespec pause={0,10000000}; nanosleep(&pause,NULL);
    }
    if(kill(target,SIGKILL)<0 && errno!=ESRCH) return false;
    until=now_ms()+kill_ms;
    while(now_ms()<until) {
        if(finished(leader,process_group)) { *pid=0; return true; }
        const struct timespec pause={0,10000000}; nanosleep(&pause,NULL);
    }
    if(finished(leader,process_group)) { *pid=0; return true; }
    return false;
}
