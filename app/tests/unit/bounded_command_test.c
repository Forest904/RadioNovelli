#define _POSIX_C_SOURCE 200809L
#include "src/platform/workers/bounded_command.h"
#include <assert.h>
#include <time.h>
#include <stdlib.h>
#include <unistd.h>
#include <sys/wait.h>
#include <fcntl.h>
#include <string.h>
static double now(void) { struct timespec t; clock_gettime(CLOCK_MONOTONIC,&t); return t.tv_sec+t.tv_nsec/1e9; }
int main(int argc,char **argv)
{
    if(argc>=4 && !strcmp(argv[1],"--bt-run")) return bounded_command((unsigned)atoi(argv[2]),&argv[3]);
    char *ok[]={"/bin/sh","-c","exit 0",0};
    char *bad[]={"/bin/sh","-c","exit 7",0};
    char *hung[]={"/bin/sh","-c","trap '' TERM; sleep 20",0};
    char *missing[]={"/nonexistent/radio4g",0};
    char *connected[]={"/bin/sh","-c","printf 'Connection successful\\n'",0};
    char *false_success[]={"/bin/sh","-c","printf 'Failed to connect\\n'; exit 0",0};
    char *connected_stderr[]={"/bin/sh","-c","printf 'Connection successful\\n' >&2",0};
    assert(bounded_command(1,ok)==0); assert(bounded_command(1,bad)==7);
    assert(bounded_command(1,missing)==127); assert(bounded_command(0,ok)==2);
    assert(bounded_command(15,ok)==0); assert(bounded_command(21,ok)==2);
    assert(bounded_command_expect(1,connected,"Connection successful")==0);
    assert(bounded_command_expect(1,connected_stderr,"Connection successful")==0);
    assert(bounded_command_expect(1,false_success,"Connection successful")==1);
    assert(bounded_command_expect(1,bad,"Connection successful")==7);
    double start=now(); assert(bounded_command(1,hung)==124); assert(now()-start<2.5);
    char cancel[]="/tmp/radio-bt-cancel-XXXXXX";
    int fd=mkstemp(cancel); assert(fd>=0); close(fd); unlink(cancel);
    assert(!setenv("RADIO_BT_CANCEL_FILE",cancel,1));
    pid_t requester=fork(); assert(requester>=0);
    if(!requester) {
        struct timespec pause={0,100000000}; nanosleep(&pause,0);
        fd=open(cancel,O_CREAT|O_WRONLY,0600); if(fd>=0) close(fd); _exit(0);
    }
    start=now(); assert(bounded_command(15,hung)==124); assert(now()-start<2.5);
    assert(waitpid(requester,0,0)==requester);
    assert(bounded_command(15,ok)==124); /* inhibition precedes spawn */
    unlink(cancel); unsetenv("RADIO_BT_CANCEL_FILE");
}
