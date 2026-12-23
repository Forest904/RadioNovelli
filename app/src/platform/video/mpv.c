#define _GNU_SOURCE
#include "src/platform/video/mpv.h"
#include <errno.h>
#include <signal.h>
#include <sys/socket.h>
#include <sys/wait.h>
#include <time.h>
#include <unistd.h>

/* One bounded read per PCM iteration. A command only completes on its own reply. */
bool mpv_step(mpv_backend_t *b,int fd,uint32_t now,const video_command_t *command,bool *flush)
{
    char bytes[4096];
    ssize_t n=recv(fd,bytes,sizeof(bytes),MSG_DONTWAIT);
    if(n>0) mpv_receive(&b->protocol,&b->session,bytes,(size_t)n);
    else if(n<0 && errno!=EAGAIN && errno!=EINTR && errno!=ECONNRESET) return false;
    if(b->protocol.failed || (b->protocol.pending && now-b->sent_at>3000)) return false;
    if(command) {
        int length=mpv_encode(&b->protocol,&b->session.snapshot,*command,bytes,sizeof(bytes));
        if(length<0 || send(fd,bytes,(size_t)length,MSG_NOSIGNAL|MSG_DONTWAIT)!=length) return false;
        b->sent_at=now;
        *flush=command->action==VIDEO_PAUSE || command->action==VIDEO_SEEK_BACK ||
            command->action==VIDEO_SEEK_FORWARD || command->action==VIDEO_SEEK_PERCENT;
    } else if(!b->protocol.pending && (b->session.snapshot.observed&VIDEO_RUNNING) &&
              now-b->sample_at>=1000) {
        /* Reserve negative request IDs for observations, never command ACKs. */
        static const char query[]=
            "{\"request_id\":-1,\"command\":[\"get_property\",\"time-pos\"]}\n"
            "{\"request_id\":-2,\"command\":[\"get_property\",\"duration\"]}\n";
        ssize_t sent=send(fd,query,sizeof(query)-1,MSG_DONTWAIT|MSG_NOSIGNAL);
        if(sent>0 && (size_t)sent!=sizeof(query)-1) return false;
        b->sample_at=now;
    }
    return true;
}
static uint32_t ms(void) { struct timespec t; clock_gettime(CLOCK_MONOTONIC,&t); return (uint32_t)((uint64_t)t.tv_sec*1000+t.tv_nsec/1000000); }
static void sleep_ms(unsigned n) { struct timespec t={n/1000,(long)(n%1000)*1000000}; nanosleep(&t,NULL); }
bool mpv_close(pid_t child,int control,int pcm)
{
    static const char quit[]="{\"command\":[\"quit\"]}\n";
    (void)send(control,quit,sizeof(quit)-1,MSG_NOSIGNAL|MSG_DONTWAIT);
    uint32_t began=ms();
    while(ms()-began<750) {
        int status;
        pid_t result=waitpid(child,&status,WNOHANG);
        if(result==child) return true;
        if(result<0 && errno!=EINTR) return false;
        /* Unblock a pending audio write while mpv restores the display. */
        char discard[4096];
        ssize_t discarded=read(pcm,discard,sizeof(discard));
        if(discarded<0 && errno!=EAGAIN && errno!=EINTR) break;
        sleep_ms(5);
    }
    if(kill(child,SIGKILL)<0 && errno!=ESRCH) return false;
    pid_t result;
    do { result=waitpid(child,NULL,0); } while(result<0 && errno==EINTR);
    return result==child;
}
