#define _POSIX_C_SOURCE 200809L
#include "src/platform/workers/bounded_command.h"
#include <errno.h>
#include <fcntl.h>
#include <signal.h>
#include <spawn.h>
#include <stdlib.h>
#include <stdio.h>
#include <string.h>
#include <sys/wait.h>
#include <time.h>
#include <unistd.h>
extern char **environ;
static volatile sig_atomic_t cancelled;
static void interrupt(int signal) { (void)signal; cancelled=1; }
static unsigned long long milliseconds(void)
{ struct timespec t; clock_gettime(CLOCK_MONOTONIC,&t); return (unsigned long long)t.tv_sec*1000+t.tv_nsec/1000000; }
static void relay_output(int fd,char tail[256],size_t *used,const char *marker,int *matched)
{
    char buffer[512]; ssize_t n;
    while((n=read(fd,buffer,sizeof(buffer)))>0) {
        /* The service helper redirects this output into its private log. */
        size_t offset=0;
        while(offset<(size_t)n) {
            ssize_t written=write(STDOUT_FILENO,buffer+offset,(size_t)n-offset);
            if(written<0 && errno==EINTR) continue;
            if(written<=0) break;
            offset+=(size_t)written;
        }
        for(ssize_t i=0;i<n;++i) {
            if(*used==255) { memmove(tail,tail+1,--*used); }
            tail[(*used)++]=buffer[i]; tail[*used]=0;
            if(strstr(tail,marker)) *matched=1;
        }
    }
}
static int execute(unsigned seconds,char *const argv[],const char *marker)
{
    if(!seconds || seconds>20 || !argv || !argv[0]) return 2;
    if(marker && (!*marker || strlen(marker)>128)) return 2;
    cancelled=0;
    const char *cancel_file=getenv("RADIO_BT_CANCEL_FILE");
    if(cancel_file && access(cancel_file,F_OK)==0) return 124;
    struct sigaction action={0},old_term,old_int;
    action.sa_handler=interrupt; sigemptyset(&action.sa_mask);
    sigaction(SIGTERM,&action,&old_term); sigaction(SIGINT,&action,&old_int);
    posix_spawnattr_t attributes; posix_spawnattr_init(&attributes);
    posix_spawnattr_setflags(&attributes,POSIX_SPAWN_SETPGROUP);
    posix_spawnattr_setpgroup(&attributes,0);
    int output[2]={-1,-1};
    posix_spawn_file_actions_t actions;
    if(marker) {
        if(pipe(output)) { posix_spawnattr_destroy(&attributes); return 125; }
        fcntl(output[0],F_SETFL,O_NONBLOCK);
        posix_spawn_file_actions_init(&actions);
        posix_spawn_file_actions_addclose(&actions,output[0]);
        posix_spawn_file_actions_adddup2(&actions,output[1],STDOUT_FILENO);
        posix_spawn_file_actions_adddup2(&actions,output[1],STDERR_FILENO);
        posix_spawn_file_actions_addclose(&actions,output[1]);
    }
    pid_t child;
    int error=posix_spawnp(&child,argv[0],marker?&actions:NULL,&attributes,argv,environ);
    posix_spawnattr_destroy(&attributes);
    if(marker) { posix_spawn_file_actions_destroy(&actions); close(output[1]); }
    int result=127;
    char tail[256]={0}; size_t used=0; int matched=0;
    if(!error) {
        unsigned long long deadline=milliseconds()+seconds*1000,kill_at=0;
        for(;;) {
            if(marker) relay_output(output[0],tail,&used,marker,&matched);
            int status=0; pid_t done=waitpid(child,&status,WNOHANG);
            if(done==child) {
                if(marker) relay_output(output[0],tail,&used,marker,&matched);
                result=kill_at?124:WIFEXITED(status)?WEXITSTATUS(status):128+WTERMSIG(status); break;
            }
            if(done<0 && errno!=EINTR) { result=125; break; }
            unsigned long long now=milliseconds();
            if(!kill_at && (cancelled || (cancel_file && access(cancel_file,F_OK)==0) || now>=deadline)) { kill(-child,SIGTERM); kill_at=now+250; }
            if(kill_at && now>=kill_at) {
                kill(-child,SIGKILL);
                /* No blocking wait on a child stuck in uninterruptible IO. */
                if(now>=kill_at+750) { result=125; break; }
            }
            const struct timespec delay={0,10000000}; nanosleep(&delay,NULL);
        }
    }
    if(marker) close(output[0]);
    sigaction(SIGTERM,&old_term,NULL); sigaction(SIGINT,&old_int,NULL);
    if(cancel_file) fprintf(stderr,"BT_HELPER_RESULT result=%d release_confirmed=%u\n",result,result!=125);
    if(marker && result==0 && !matched) return 1;
    return result;
}
int bounded_command(unsigned seconds,char *const argv[])
{ return execute(seconds,argv,NULL); }
int bounded_command_expect(unsigned seconds,char *const argv[],const char *marker)
{ return execute(seconds,argv,marker); }
