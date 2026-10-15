#define _GNU_SOURCE
#include "platform/bt_output.h"
#include <errno.h>
#include <fcntl.h>
#include <pthread.h>
#include <stdatomic.h>
#include <signal.h>
#include <spawn.h>
#include <stdio.h>
#include <string.h>
#include <sys/wait.h>
#include <time.h>
#include <unistd.h>
extern char **environ;
#ifndef RADIO_APLAY_PATH
#define RADIO_APLAY_PATH "/usr/bin/aplay"
#endif
static pthread_mutex_t target_lock=PTHREAD_MUTEX_INITIALIZER;
static char target[18];
static char preferred[18];
static atomic_int output_state;
void bt_output_set_state(audio_output_state_t state) { atomic_store(&output_state,state); }
audio_output_state_t bt_output_state(void) { return (audio_output_state_t)atomic_load(&output_state); }
static bool mac(const char *s)
{
    if(!s || strlen(s)!=17) return false;
    for(unsigned i=0;i<17;++i) {
        if(i%3==2) { if(s[i]!=':') return false; }
        else if(!((s[i]>='0' && s[i]<='9') || (s[i]>='A' && s[i]<='F') ||
                  (s[i]>='a' && s[i]<='f'))) return false;
    }
    return true;
}
void bt_output_publish(const char *address)
{
    pthread_mutex_lock(&target_lock);
    snprintf(target,sizeof(target),"%s",mac(address)?address:"");
    pthread_mutex_unlock(&target_lock);
}
bool bt_output_target(char address[18])
{
    pthread_mutex_lock(&target_lock);
    memcpy(address,target,sizeof(target));
    pthread_mutex_unlock(&target_lock);
    return address[0]!=0;
}
void bt_output_lock_target(const char *address)
{
    pthread_mutex_lock(&target_lock);
    snprintf(preferred,sizeof(preferred),"%s",mac(address)?address:"");
    pthread_mutex_unlock(&target_lock);
}
bool bt_output_preferred(char address[18])
{
    pthread_mutex_lock(&target_lock);
    memcpy(address,preferred,sizeof(preferred));
    pthread_mutex_unlock(&target_lock);
    return address[0]!=0;
}
static bool reap(pid_t pid)
{
    if(pid<=0) return true;
    if(kill(pid,SIGTERM)<0 && errno!=ESRCH) return false;
    for(unsigned i=0;i<100;++i) {
        int status; pid_t n=waitpid(pid,&status,WNOHANG);
        if(n==pid || (n<0 && errno==ECHILD)) return true;
        if(n<0 && errno!=EINTR) return false;
        const struct timespec delay={0,10000000}; nanosleep(&delay,NULL);
    }
    if(kill(pid,SIGKILL)<0 && errno!=ESRCH) return false;
    int status; while(waitpid(pid,&status,0)<0) if(errno!=EINTR) return errno==ECHILD;
    return true;
}
bool bt_output_open(bt_output_t *b,const char address[18],unsigned rate)
{
    *b=(bt_output_t){.fd=-1};
    if(!mac(address) || (rate!=44100 && rate!=48000)) return false;
    int pipefd[2]; if(pipe2(pipefd,O_CLOEXEC)) return false;
    posix_spawn_file_actions_t actions;
    if(posix_spawn_file_actions_init(&actions)) { close(pipefd[0]); close(pipefd[1]); return false; }
    bool ok=!posix_spawn_file_actions_adddup2(&actions,pipefd[0],STDIN_FILENO) &&
        !posix_spawn_file_actions_addclose(&actions,pipefd[1]);
    char device[112],frequency[8];
    /* App PCM attenuation is the volume authority. Reset BlueALSA local gain
     * on every open/reconnect; never import a remote volume into controls.
     * pcm.bluealsa in the pinned 20-bluealsa.conf already wraps a plug PCM. */
    snprintf(device,sizeof(device),"bluealsa:DEV=%s,PROFILE=a2dp,VOL=100,SOFTVOL=yes",address);
    snprintf(frequency,sizeof(frequency),"%u",rate);
    char *args[]={"aplay","-q","-D",device,"-t","raw","-f","S16_LE","-c","2","-r",frequency,"-",NULL};
    pid_t pid=0;
    if(ok) ok=posix_spawn(&pid,RADIO_APLAY_PATH,&actions,NULL,args,environ)==0;
    posix_spawn_file_actions_destroy(&actions); close(pipefd[0]);
    if(!ok) { close(pipefd[1]); return false; }
    if(fcntl(pipefd[1],F_SETFL,O_NONBLOCK)<0) { close(pipefd[1]); (void)reap(pid); return false; }
    b->fd=pipefd[1]; b->pid=pid; b->rate=rate;
    memcpy(b->address,address,sizeof(b->address));
    fprintf(stderr,"BT_AUDIO_OPEN device=%s input=%u/S16_LE/stereo conversion=alsa-plug\n",address,rate);
    return true;
}
int bt_output_write(bt_output_t *b,const int16_t *data,unsigned frames,unsigned volume,bool muted)
{
    if(b->fd<0 || !b->pid || frames>1152) return -1;
    int status; pid_t n;
    do { n=waitpid(b->pid,&status,WNOHANG); } while(n<0 && errno==EINTR);
    if(n!=0) {
        if(n==b->pid || (n<0 && errno==ECHILD)) b->pid=0;
        return -1;
    }
    if(!frames) return 0;
    if(volume>100) volume=100;
    int16_t scaled[1152*2];
    for(unsigned i=0;i<frames*2;++i) scaled[i]=muted?0:(int16_t)((int32_t)data[i]*(int32_t)volume/100);
    ssize_t wrote=write(b->fd,scaled,frames*4);
    if(wrote<0 && (errno==EAGAIN || errno==EINTR)) return 0;
    if(wrote<0 || wrote%4) return -1;
    return (int)(wrote/4);
}
bool bt_output_close(bt_output_t *b)
{
    if(b->fd>=0) close(b->fd);
    b->fd=-1;
    bool ok=reap(b->pid); b->pid=0; b->address[0]=0;
    fprintf(stderr,"BT_AUDIO_CLOSE safe=%u\n",ok);
    return ok;
}
