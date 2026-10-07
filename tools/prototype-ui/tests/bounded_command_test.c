#define _POSIX_C_SOURCE 200809L
#include "platform/bounded_command.h"
#include <assert.h>
#include <time.h>
static double now(void) { struct timespec t; clock_gettime(CLOCK_MONOTONIC,&t); return t.tv_sec+t.tv_nsec/1e9; }
int main(void)
{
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
}
