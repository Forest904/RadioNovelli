#define _POSIX_C_SOURCE 200809L
#include <assert.h>
#include <spawn.h>
#include <signal.h>
#include <sys/wait.h>
#include <time.h>
#include <unistd.h>
static unsigned ms,terms,kills;
static int fake_spawn(pid_t *pid,const char *path,const posix_spawn_file_actions_t *actions,
    const posix_spawnattr_t *attributes,char *const argv[],char *const env[])
{ (void)path; (void)actions; (void)attributes; (void)argv; (void)env; *pid=123; return 0; }
static pid_t fake_wait(pid_t pid,int *status,int flags)
{ (void)status; assert(pid==123 && flags==WNOHANG); return 0; }
static int fake_kill(pid_t pid,int signal)
{ assert(pid==-123); if(signal==SIGTERM) ++terms; else if(signal==SIGKILL) ++kills; return 0; }
static int fake_clock(clockid_t id,struct timespec *t)
{ (void)id; t->tv_sec=ms/1000; t->tv_nsec=(ms%1000)*1000000; return 0; }
static int fake_sleep(const struct timespec *delay,struct timespec *left)
{ (void)delay; (void)left; ms+=10; return 0; }
#define posix_spawnp fake_spawn
#define waitpid fake_wait
#define kill fake_kill
#define clock_gettime fake_clock
#define nanosleep fake_sleep
#include "src/platform/workers/bounded_command.c"
int main(void)
{
    char *argv[]={"fixture-uninterruptible-child",NULL};
    assert(bounded_command(1,argv)==125); /* deadline != release */
    assert(terms==1 && kills>0 && ms>=2000 && ms<2100);
    return 0;
}
