#define _GNU_SOURCE
#include "src/platform/audio/bt_output.h"
#include "src/core/audio/output_volume.h"
#include "src/platform/workers/child_reap.h"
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
/* One aplay owner per process, independent of the lifetime of a stream.
 * Never retain a pointer into a worker's stack. Only that worker uses its fd. */
typedef enum { BT_CLOSED, BT_ACTIVE, BT_CLOSING, BT_UNCERTAIN } bt_phase_t;
static pthread_mutex_t owner_lock=PTHREAD_MUTEX_INITIALIZER;
static _Atomic bt_phase_t phase;
audio_output_state_t bt_output_state(void)
{ return phase==BT_UNCERTAIN ? AUDIO_OUTPUT_BT_ERROR : atomic_load(&output_state); }
static pid_t retained;
static uint64_t generation;

static bool idle_locked(void)
{
    if(phase==BT_UNCERTAIN) {
        pid_t observed;
        do { observed=waitpid(retained,NULL,WNOHANG); } while(observed<0 && errno==EINTR);
        if(observed==retained || (observed<0 && errno==ECHILD)) {
            retained=0;
            phase=BT_CLOSED;
        }
    }
    return phase==BT_CLOSED;
}

bool bt_output_idle(void)
{
    if(pthread_mutex_trylock(&owner_lock)) return false;
    bool ok=idle_locked();
    pthread_mutex_unlock(&owner_lock);
    return ok;
}

static bool spawn_output(bt_output_t *b,const char address[18],unsigned rate)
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
    if(ok) ok=fcntl(pipefd[1],F_SETFL,O_NONBLOCK)==0;
    pid_t pid=0;
    if(ok) ok=posix_spawn(&pid,RADIO_APLAY_PATH,&actions,NULL,args,environ)==0;
    posix_spawn_file_actions_destroy(&actions); close(pipefd[0]);
    if(!ok) { close(pipefd[1]); return false; }
    b->fd=pipefd[1]; b->pid=pid; b->rate=rate;
    memcpy(b->address,address,sizeof(b->address));
    fprintf(stderr,"BT_AUDIO_OPEN device=%s input=%u/S16_LE/stereo conversion=alsa-plug\n",address,rate);
    return true;
}
bool bt_output_open(bt_output_t *b,const char address[18],unsigned rate)
{
    if(pthread_mutex_trylock(&owner_lock)) return false;
    bool ok=idle_locked() && !bt_output_owned(b) && spawn_output(b,address,rate);
    if(ok) {
        b->generation=++generation;
        phase=BT_ACTIVE;
    }
    pthread_mutex_unlock(&owner_lock);
    return ok;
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
    bool silent=output_silent(volume,muted);
    for(unsigned i=0;i<frames*2;++i) scaled[i]=silent?0:(int16_t)((int32_t)data[i]*(int32_t)volume/100);
    ssize_t wrote=write(b->fd,scaled,frames*4);
    if(wrote<0 && (errno==EAGAIN || errno==EINTR)) return 0;
    if(wrote<0 || wrote%4) return -1;
    return (int)(wrote/4);
}
bool bt_output_close(bt_output_t *b)
{
    if(!bt_output_owned(b)) return true;
    pthread_mutex_lock(&owner_lock);
    bool ok=true;
    if(b->generation==generation && phase==BT_ACTIVE) {
        phase=BT_CLOSING;
        if(b->fd>=0) close(b->fd);
        b->fd=-1;
        retained=b->pid;
        ok=child_reap(&retained,false,1000,750);
        phase=ok?BT_CLOSED:BT_UNCERTAIN;
        if(!ok) atomic_store(&output_state,AUDIO_OUTPUT_BT_ERROR);
    } else if(b->generation==generation) {
        ok=idle_locked();
    }
    /* A newer generation could only start after this child was observed. */
    if(ok) *b=(bt_output_t){.fd=-1};
    pthread_mutex_unlock(&owner_lock);
    fprintf(stderr,"BT_AUDIO_CLOSE safe=%u pid=%ld\n",ok,(long)b->pid);
    return ok;
}
