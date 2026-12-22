#define _POSIX_C_SOURCE 200809L
#include "src/platform/workers/child_reap.h"
#include <assert.h>
#include <signal.h>
#include <stdio.h>
#include <sys/wait.h>
#include <unistd.h>

int main(void)
{
    pid_t child=fork();
    assert(child>=0);
    if(child==0) {
        signal(SIGTERM,SIG_IGN);
        for(;;) pause();
    }
    assert(child_reap(&child,false,50,500));
    assert(child==0);
    assert(child_reap(&child,false,0,0));
    int ready[2]; assert(pipe(ready)==0);
    child=fork(); assert(child>=0);
    if(child==0) {
        close(ready[0]);
        assert(setsid()>0);
        signal(SIGTERM,SIG_IGN);
        assert(write(ready[1],"x",1)==1);
        for(;;) pause();
    }
    close(ready[1]); char signal_byte;
    assert(read(ready[0],&signal_byte,1)==1); close(ready[0]);
    assert(child_reap(&child,true,50,500));
    assert(child==0);
    puts("PASS: child exit is observed before ownership is cleared");
    return 0;
}
