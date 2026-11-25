#define _GNU_SOURCE
#include "services/pcm_equalizer.h"
#include "platform/eq_settings.h"
#include "platform/web_linux.h"
#include "platform/web_pcm.h"
#include "platform/bt_output.h"
#include "platform/board_port.h"
#include "services/web_decode.h"
#include <errno.h>
#include <fcntl.h>
#include <poll.h>
#include <signal.h>
#include <spawn.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/wait.h>
#include <sys/resource.h>
#include <time.h>
#include <unistd.h>
extern char **environ;
static uint32_t ms(void)
{
    struct timespec t; clock_gettime(CLOCK_MONOTONIC,&t);
    return (uint32_t)((uint64_t)t.tv_sec*1000+t.tv_nsec/1000000);
}
static void pause_ms(unsigned n)
{ struct timespec t={n/1000,(long)(n%1000)*1000000}; nanosleep(&t,NULL); }
static bool delay(web_linux_t *w,unsigned n)
{
    uint32_t start=ms();
    while(ms()-start<n) { if(atomic_load(&w->cancel)) return false; pause_ms(5); }
    return !atomic_load(&w->cancel);
}
static bool gpio(board_control_t pin,unsigned value)
{
    if(!board_request(pin,value)) return false;
    uint32_t start=ms();
    do {
        unsigned actual;
        if(board_read(pin,&actual) && actual==value) return true;
        pause_ms(5);
    } while(ms()-start<500);
    return false;
}
static bool safe_gpio(void)
{
    bool ok=gpio(BOARD_AMP_UNMUTE,0);
    if(!gpio(BOARD_AMP_FAULT,1)) ok=false;
    if(!gpio(BOARD_AMP_POWER,0)) ok=false;
    if(!gpio(BOARD_SPEAKER_L,0)) ok=false;
    if(!gpio(BOARD_SPEAKER_R,0)) ok=false;
    return ok;
}
static void phase(web_linux_t *w,web_phase_t p)
{
    if(atomic_exchange(&w->phase,p)!=(int)p)
        fprintf(stderr,"WEB_STATE phase=%u\n",p);
}
static bool spawn_decoder(const char *url,int *fd,pid_t *pid)
{
    int pipefd[2]; if(pipe2(pipefd,O_CLOEXEC)) return false;
    posix_spawn_file_actions_t actions;
    if(posix_spawn_file_actions_init(&actions)) { close(pipefd[0]); close(pipefd[1]); return false; }
    bool ok=posix_spawn_file_actions_adddup2(&actions,pipefd[1],STDOUT_FILENO)==0;
    char *args[]={"radio4g-ui","--web-decode",(char *)url,NULL};
    if(ok) ok=posix_spawn(pid,"/proc/self/exe",&actions,NULL,args,environ)==0;
    posix_spawn_file_actions_destroy(&actions); close(pipefd[1]);
    if(!ok) { close(pipefd[0]); return false; }
    *fd=pipefd[0];
    if(fcntl(*fd,F_SETFL,O_NONBLOCK)<0) { kill(*pid,SIGKILL); waitpid(*pid,NULL,0); close(*fd); *fd=-1; *pid=0; return false; }
    return true;
}
static void *run(void *context)
{
    pcm_equalizer_t *eq=NULL;
    web_linux_t *w=context;
    int fd=-1; pid_t child=0;
    enum { CAPACITY=96000 };
    int16_t *buffer=calloc(CAPACITY,4);
    unsigned head=0,count=0,rate=0,filtered=0;
    unsigned char wire[sizeof(web_packet_t)+1152*4]; size_t used=0;
    bool connected=false,opened=false,powered=false,playing=false;
    bool bt_mode=false;
    bt_output_t bt={.fd=-1};
    bool failed=true;
    uint32_t last=ms(),started=last;
    unsigned old_volume=101; bool old_mute=false;
    uint64_t total=0;
    const char *stage="preflight";
    if(!buffer || !safe_gpio() || atomic_load(&w->cancel)) goto cleanup;
    if(w->raw_fd>=0) {
        fd=w->raw_fd; w->raw_fd=-1; connected=true; rate=48000;
        if(atomic_load(&w->output)==0) {
            opened=true;
            if(!web_pcm_open(rate) || !web_pcm_route() ||
               !gpio(BOARD_AMP_POWER,1) || !delay(w,2000) ||
               !gpio(BOARD_AMP_FAULT,0) || !delay(w,1000)) goto cleanup;
            powered=true;
        }
        phase(w,WEB_CONNECTED);
    } else if(!spawn_decoder(w->url,&fd,&child)) goto cleanup;
    const bool raw=connected;
    unsigned route=eq_settings_snapshot().route;
    if(!raw && route==2) { bt_mode=true; bt_output_set_state(AUDIO_OUTPUT_BT_WAIT); }
    uint32_t raw_clock=ms();
    uint64_t raw_credit=0; /* Frame-milliseconds; at most 100 ms of lead. */
    while(!atomic_load(&w->cancel)) {
        unsigned selected=eq_settings_snapshot().route;
        if(!raw && selected!=route) {
            route=selected;
            if(route==1 && bt_mode) {
                if(bt.fd>=0 && !bt_output_close(&bt)) goto cleanup;
                bt_output_lock_target(NULL);
                bt_mode=playing=false;
                head=count=filtered=0;
                pcm_equalizer_close(&eq);
                bt_output_set_state(AUDIO_OUTPUT_NONE);
            }
            if(route==2 && !bt_mode) {
                if((opened || powered) && !safe_gpio()) goto cleanup;
                if(opened && !web_pcm_close()) goto cleanup;
                opened=powered=playing=false;
                bt_mode=true;
                head=count=filtered=0;
                pcm_equalizer_close(&eq);
                bt_output_set_state(AUDIO_OUTPUT_BT_WAIT);
            }
        }
        char address[18]; bool linked=(raw || route!=1) && bt_output_target(address);
        if(raw) {
            bool want_bt=atomic_load(&w->output)==1;
            if(!want_bt && bt_mode) {
                if(bt.fd>=0 && !bt_output_close(&bt)) goto cleanup;
                bt_output_lock_target(NULL); bt_mode=false; playing=false; head=count=filtered=0; pcm_equalizer_close(&eq);
                bt_output_set_state(AUDIO_OUTPUT_NONE);
            }
            if(!want_bt) linked=false;
            else if(!bt_mode) {
                if((opened || powered) && !safe_gpio()) goto cleanup;
                if(opened && !web_pcm_close()) goto cleanup;
                opened=powered=playing=false; bt_mode=true; head=count=filtered=0; pcm_equalizer_close(&eq);
                bt_output_set_state(AUDIO_OUTPUT_BT_WAIT);
            }
        }
        if(linked && !bt_mode) {
            /* The speaker path is closed before any Bluetooth PCM is opened. */
            if((opened || powered) && !safe_gpio()) goto cleanup;
            if(opened && !web_pcm_close()) goto cleanup;
            opened=powered=playing=false; bt_mode=true;
            if(filtered) { head=(head+filtered)%CAPACITY; count-=filtered; filtered=0; }
            pcm_equalizer_close(&eq);
            bt_output_lock_target(address);
            bt_output_set_state(AUDIO_OUTPUT_BT_WAIT);
            fprintf(stderr,"WEB_OUTPUT bluetooth pending=1\n");
        }
        if(bt_mode && bt.fd>=0 && (!linked || strcmp(bt.address,address))) {
            if(!bt_output_close(&bt)) goto cleanup;
            playing=false; phase(w,WEB_BUFFERING);
            bt_output_set_state(AUDIO_OUTPUT_BT_WAIT);
            fprintf(stderr,"WEB_OUTPUT bluetooth waiting_link=1\n");
        }
        if(bt_mode && !linked) { head=count=filtered=0; pcm_equalizer_close(&eq); }
        stage="network-or-format";
        /* One bounded packet per iteration; a full PCM ring backpressures the child. */
        if(raw) {
            uint32_t now=ms(); raw_credit+=(uint64_t)(now-raw_clock)*48000; raw_clock=now;
            if(raw_credit>4800000) raw_credit=4800000;
        }
        if(raw && count<=4800 && raw_credit>=1000) {
            size_t allowed=(size_t)(raw_credit/1000);
            if(allowed>1152) allowed=1152;
            ssize_t n=read(fd,wire+used,allowed*4-used);
            if(n>0) used+=(size_t)n;
            else if(n<0 && errno!=EAGAIN && errno!=EINTR) goto cleanup;
            unsigned frames=(unsigned)(used/4);
            for(unsigned i=0;i<frames;++i)
                memcpy(buffer+2*((head+count+i)%CAPACITY),wire+i*4,4);
            count+=frames;
            raw_credit-=(uint64_t)frames*1000;
            if(frames) { last=ms(); used-=frames*4; memmove(wire,wire+frames*4,used); }
        } else if(!raw && count<=CAPACITY-1152) {
            size_t target=sizeof(web_packet_t);
            web_packet_t packet;
            if(used>=sizeof(packet)) {
                memcpy(&packet,wire,sizeof(packet));
                if(packet.magic!=WEB_PACKET_MAGIC || packet.frames>1152 ||
                   (packet.kind!=WEB_PACKET_CONNECTED && packet.kind!=WEB_PACKET_PCM && packet.kind!=WEB_PACKET_ERROR)) goto cleanup;
                target+=packet.frames*4;
            }
            ssize_t n=read(fd,wire+used,target-used);
            if(n>0) used+=(size_t)n;
            else if(n==0) goto cleanup;
            else if(errno!=EAGAIN && errno!=EINTR) goto cleanup;
            if(used>=sizeof(packet)) {
                memcpy(&packet,wire,sizeof(packet));
                if(packet.magic!=WEB_PACKET_MAGIC || packet.frames>1152) goto cleanup;
                if(packet.kind==WEB_PACKET_ERROR && packet.frames==0) {
                    atomic_store(&w->error,packet.rate<=WEB_ERROR_NETWORK?(int)packet.rate:WEB_ERROR_FORMAT);
                    goto cleanup;
                } else if(packet.kind==WEB_PACKET_CONNECTED && packet.frames==0) {
                    if(connected) goto cleanup;
                    connected=true; phase(w,WEB_CONNECTED); used=0;
                } else if(packet.kind==WEB_PACKET_PCM && used==sizeof(packet)+packet.frames*4) {
                    if(!connected || !packet.frames || (packet.rate!=44100 && packet.rate!=48000) ||
                       (rate && rate!=packet.rate)) goto cleanup;
                    rate=packet.rate;
                    for(unsigned i=0;i<packet.frames;++i)
                        memcpy(buffer+2*((head+count+i)%CAPACITY),wire+sizeof(packet)+i*4,4);
                    count+=packet.frames; used=0; last=ms();
                    if(!playing) phase(w,WEB_BUFFERING);
                }
            }
        }
        if(!raw && (ms()-last>8000 || (!playing && !powered && !bt_mode && ms()-started>20000))) goto cleanup;
        if(!playing && rate && count>=(raw?rate/10:rate)) {
            stage="pcm-open-route";
            if(bt_mode) {
                if(!linked) { head=count=filtered=0; pcm_equalizer_close(&eq); continue; }
                if(bt.fd<0 && !bt_output_open(&bt,address,rate)) {
                    fprintf(stderr,"WEB_OUTPUT bluetooth open_failed=1\n");
                    bt_output_set_state(AUDIO_OUTPUT_BT_ERROR);
                    head=count=filtered=0; pcm_equalizer_close(&eq); pause_ms(500); continue;
                }
                bt_output_set_state(AUDIO_OUTPUT_BT_ACTIVE);
            } else {
                if(!opened) { opened=true; if(!web_pcm_open(rate) || !web_pcm_route()) goto cleanup; }
                stage="amp-start";
                if(!powered) {
                    if(atomic_load(&w->cancel) || !gpio(BOARD_AMP_POWER,1) || !delay(w,2000) ||
                       !gpio(BOARD_AMP_FAULT,0) || !delay(w,1000)) goto cleanup;
                    powered=true;
                }
                char latest[18];
                if((raw ? atomic_load(&w->output)==1 : route!=1) && bt_output_target(latest)) {
                    if(!safe_gpio() || !web_pcm_close()) goto cleanup;
                    opened=powered=false; bt_mode=true;
                    bt_output_lock_target(latest);
                    bt_output_set_state(AUDIO_OUTPUT_BT_WAIT);
                    continue;
                }
                if(atomic_load(&w->cancel)) goto cleanup;
                if(!web_pcm_volume(atomic_load(&w->volume),atomic_load(&w->muted))) goto cleanup;
                if(atomic_load(&w->cancel) || !gpio(BOARD_AMP_UNMUTE,1)) goto cleanup;
                bt_output_set_state(AUDIO_OUTPUT_INTERNAL);
            }
            playing=true;
        }
        if(playing) {
            stage="pcm-playback";
            unsigned volume=atomic_load(&w->volume); bool muted=atomic_load(&w->muted);
            if(volume!=old_volume || muted!=old_mute) {
                if(!bt_mode && !web_pcm_volume(volume,muted)) goto cleanup;
                old_volume=volume; old_mute=muted;
                fprintf(stderr,"WEB_VOLUME percent=%u muted=%u raw=%u\n",volume,muted,muted?0:(volume*16+50)/100);
            }
            if(!count) {
                if(!bt_mode && (!gpio(BOARD_AMP_UNMUTE,0) || !web_pcm_reset())) goto cleanup;
                playing=false; phase(w,WEB_BUFFERING);
            } else {
                unsigned frames=count<1024?count:1024;
                if(frames>CAPACITY-head) frames=CAPACITY-head;
                if(atomic_load(&w->cancel)) goto cleanup;
                if(!filtered && !raw) {
                    eq_output_t output=bt_mode?EQ_BLUETOOTH:EQ_INTERNAL;
                    if(!pcm_equalizer_process(&eq,rate,eq_settings_snapshot().curve[output],
                                              buffer+head*2,frames)) goto cleanup;
                    filtered=frames;
                }
                if(!raw) frames=filtered;
                int n=bt_mode?bt_output_write(&bt,buffer+head*2,frames,volume,muted):
                    web_pcm_write(buffer+head*2,frames);
                if(bt_mode && n<0) {
                    (void)bt_output_close(&bt); playing=false; head=count=filtered=0; pcm_equalizer_close(&eq);
                    bt_output_set_state(AUDIO_OUTPUT_BT_ERROR);
                    phase(w,WEB_BUFFERING); pause_ms(500); continue;
                }
                if(n<0 || (unsigned)n>frames) goto cleanup;
                if(n) {
                    if(!raw) filtered-=(unsigned)n;
                    head=(head+(unsigned)n)%CAPACITY; count-=(unsigned)n; total+=(unsigned)n;
                    phase(w,WEB_LISTENING);
                }
            }
        }
        pause_ms(2);
    }
    failed=false;
cleanup:
    pcm_equalizer_close(&eq);
    if(failed && !atomic_load(&w->error)) atomic_store(&w->error,total?WEB_ERROR_NETWORK:WEB_ERROR_UNREACHABLE);
    if(failed && !atomic_load(&w->cancel)) fprintf(stderr,"WEB_ERROR stage=%s errno=%d\n",stage,errno);
    if(atomic_load(&w->cancel)) failed=false;
    /* Mute and power down before stopping PCM/decoder; attempt every cleanup. */
    w->safe=safe_gpio();
    if(opened && !web_pcm_close()) w->safe=false;
    if(bt.fd>=0 && !bt_output_close(&bt)) w->safe=false;
    if(bt_mode) bt_output_lock_target(NULL);
    bt_output_set_state(AUDIO_OUTPUT_NONE);
    if(child>0) {
        if(kill(child,SIGKILL)<0 && errno!=ESRCH) w->safe=false;
        int status; pid_t result; struct rusage usage={0};
        do { result=wait4(child,&status,0,&usage); } while(result<0 && errno==EINTR);
        if(result!=child) w->safe=false;
        else fprintf(stderr,"WEB_DECODER_USAGE wall_ms=%u maxrss_kib=%ld cpu_us=%lld\n",ms()-started,
            usage.ru_maxrss,(long long)(usage.ru_utime.tv_sec+usage.ru_stime.tv_sec)*1000000+
            usage.ru_utime.tv_usec+usage.ru_stime.tv_usec);
    }
    if(fd>=0) close(fd);
    if(w->raw_fd>=0) { close(w->raw_fd); w->raw_fd=-1; }
    free(buffer); w->failed=failed;
    if(failed || !w->safe) phase(w,WEB_FAILED);
    fprintf(stderr,"WEB_CLEANUP safe=%u failed=%u cancelled=%u pcm_frames=%llu\n",w->safe,failed,
        atomic_load(&w->cancel),(unsigned long long)total);
    atomic_store(&w->done,true);
    return NULL;
}
void web_linux_init(web_linux_t *w)
{
    memset(w,0,sizeof(*w)); w->raw_fd=-1; atomic_init(&w->output,0); atomic_init(&w->cancel,false); atomic_init(&w->done,false);
    atomic_init(&w->volume,33); atomic_init(&w->muted,false); atomic_init(&w->phase,WEB_CONNECTING); atomic_init(&w->error,0);
}
bool web_linux_start(web_linux_t *w,const char *url)
{
    if(w->running || !url || strlen(url)>=sizeof(w->url) || (strncmp(url,"http://",7) && strncmp(url,"https://",8))) return false;
    strcpy(w->url,url); w->safe=false; w->failed=false;
    atomic_store(&w->cancel,false); atomic_store(&w->done,false); atomic_store(&w->phase,WEB_CONNECTING); atomic_store(&w->error,0);
    if(pthread_create(&w->thread,NULL,run,w)) return false;
    w->running=true; return true;
}
void web_linux_stop(web_linux_t *w) { atomic_store(&w->cancel,true); }
bool web_linux_poll(web_linux_t *w)
{
    if(!w->running || !atomic_load(&w->done)) return false;
    if(pthread_tryjoin_np(w->thread,NULL)) return false;
    w->running=false; return true;
}

bool web_linux_start_pcm(web_linux_t *w,int fd)
{
    if(w->running || fd<0) return false;
    w->raw_fd=fcntl(fd,F_DUPFD_CLOEXEC,3);
    if(w->raw_fd<0) return false;
    w->safe=false; w->failed=false;
    atomic_store(&w->cancel,false); atomic_store(&w->done,false);
    atomic_store(&w->phase,WEB_CONNECTING); atomic_store(&w->error,0);
    if(pthread_create(&w->thread,NULL,run,w)) {
        close(w->raw_fd); w->raw_fd=-1; w->safe=true; return false;
    }
    w->running=true; return true;
}
