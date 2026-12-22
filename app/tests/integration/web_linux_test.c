#define _POSIX_C_SOURCE 200809L
#include "src/platform/audio/eq_settings.h"
#include "src/platform/audio/web_linux.h"
#include "src/platform/audio/web_pcm.h"
#include "src/platform/linux/board_port.h"
#include "src/platform/audio/bt_output.h"
#include "src/services/media/web_decode.h"
#include "src/core/audio/presets.h"
#include <math.h>
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <fcntl.h>
#include <unistd.h>
#include <errno.h>
static unsigned levels[BOARD_CONTROL_COUNT]={0,1,0,0,0,0,0,1};
static bool opened,fail_write,fail_cleanup,expect_silence,volume_confirmed;
static unsigned writes,unmutes;
static atomic_bool bt_link;
static unsigned bt_writes,bt_opens,bt_closes;
static atomic_int output_state;
static bool fail_bt_open;
void bt_output_publish(const char *address) { atomic_store(&bt_link,address && *address); }
bool bt_output_target(char address[18])
{ if(!atomic_load(&bt_link)) { address[0]=0; return false; } strcpy(address,"F0:D3:1F:3D:29:F7"); return true; }
void bt_output_lock_target(const char *address) { (void)address; }
bool bt_output_preferred(char address[18]) { address[0]=0; return false; }
void bt_output_set_state(audio_output_state_t state) { atomic_store(&output_state,state); }
audio_output_state_t bt_output_state(void) { return (audio_output_state_t)atomic_load(&output_state); }
bool bt_output_open(bt_output_t *b,const char address[18],unsigned rate)
{
    assert(!levels[BOARD_AMP_POWER] && !levels[BOARD_AMP_UNMUTE]);
    assert(rate==48000 && !strcmp(address,"F0:D3:1F:3D:29:F7"));
    if(fail_bt_open) return false;
    *b=(bt_output_t){.fd=99,.pid=1,.rate=rate}; strcpy(b->address,address); ++bt_opens; return true;
}
int bt_output_write(bt_output_t *b,const int16_t *p,unsigned frames,unsigned volume,bool muted)
{
    (void)p; assert(b->fd==99 && volume<=100 && !levels[BOARD_AMP_POWER]);
    assert(!expect_silence || muted || !volume); ++bt_writes; const struct timespec t={0,20000000}; nanosleep(&t,NULL); return (int)frames;
}
bool bt_output_close(bt_output_t *b) { if(b->fd>=0) ++bt_closes; b->fd=-1; b->pid=0; return true; }
static uint32_t clock_ms(void)
{ struct timespec t; clock_gettime(CLOCK_MONOTONIC,&t); return (uint32_t)((uint64_t)t.tv_sec*1000+t.tv_nsec/1000000); }
bool board_request(board_control_t pin,unsigned value)
{
    if(pin==BOARD_AMP_UNMUTE && value) { assert(volume_confirmed && opened && levels[BOARD_AMP_POWER] && !levels[BOARD_AMP_FAULT]); ++unmutes; }
    if(fail_cleanup && writes && pin==BOARD_AMP_POWER && !value) return false;
    levels[pin]=value; return true;
}
bool board_read(board_control_t pin,unsigned *value) { *value=levels[pin]; return true; }
bool web_pcm_open(unsigned rate) { assert(rate==48000); assert(!levels[BOARD_AMP_POWER]); opened=true; volume_confirmed=false; return true; }
bool web_pcm_route(output_endpoint_t output) { (void)output; assert(opened); return true; }
bool web_pcm_volume(unsigned v,bool muted) { assert(v<=100 && (!expect_silence || muted || !v)); volume_confirmed=true; return true; }
static bool bypass_expected,eq_case;
static atomic_bool eq_done;
static double energy[4];

/* Accept only part of each block, change curves between writes and check
 * that the worker never processes the outstanding suffix twice. */
static int measure_eq(const int16_t *p,unsigned frames)
{
    static const unsigned presets[]={EQ_NATURAL,EQ_BASS,EQ_SPEECH,EQ_NATURAL};
    static unsigned pos,remaining;
    static int16_t suffix[2048];
    if(atomic_load(&eq_done)) return 0;
    assert(frames<=1024);
    if(remaining) assert(frames==remaining && !memcmp(suffix,p,frames*4));
    unsigned take=frames>384?384:frames;
    for(unsigned i=0;i<take;i++,pos++) {
        unsigned phase=pos/24000;
        if(phase<4 && pos%24000>=6000) energy[phase]+=(double)p[i*2]*p[i*2];
    }
    remaining=frames-take;
    memcpy(suffix,p+2*take,remaining*4);
    if(pos>=96000) atomic_store(&eq_done,true);
    else if(pos/24000!=(pos-take)/24000) {
        eq_preferences_t next={0};
        next.curve[EQ_INTERNAL]=eq_factory(presets[pos/24000])->curve;
        eq_settings_publish(next);
    }
    struct timespec pause={0,6000000};
    nanosleep(&pause,NULL);
    return (int)take;
}
int web_pcm_write(const int16_t *p,unsigned frames)
{
    (void)p; assert(opened); assert(levels[BOARD_AMP_UNMUTE]);
    if(eq_case) return measure_eq(p,frames);
    assert(eq_settings_state()==(bypass_expected?EQ_WAITING:EQ_RUNNING));
    if(fail_write) return -1;
    static uint32_t last;
    if(clock_ms()-last<23) return 0;
    last=clock_ms(); ++writes; return (int)frames;
}
bool web_pcm_reset(void) { assert(!levels[BOARD_AMP_UNMUTE]); return true; }
bool web_pcm_close(void) { assert(!levels[BOARD_AMP_UNMUTE]); opened=false; return true; }
int main(int argc,char **argv)
{
    if(argc==3 && !strcmp(argv[1],"--web-decode")) return web_decode(argv[2]);
    assert(argc==3);
    const char *mode=argv[2];
    bool raw_case=!strcmp(mode,"browser-pcm");
    bypass_expected=raw_case;
    int raw_pipe[2]={-1,-1};
    uint64_t raw_bytes=0;
    unsigned char raw_samples[4096]={1};
    if(raw_case) {
        assert(pipe(raw_pipe)==0);
        assert(fcntl(raw_pipe[0],F_SETFL,O_NONBLOCK)==0);
        assert(fcntl(raw_pipe[1],F_SETFL,O_NONBLOCK)==0);
    }
    eq_preferences_t settings={0};
    eq_case=!strcmp(mode,"eq");
    settings.curve[EQ_INTERNAL].db[2]=eq_case?0:-3;
    settings.curve[EQ_BLUETOOTH].db[0]=2;
    eq_settings_publish(settings);
    bool bt_case=!strncmp(mode,"bt-",3);
    fail_bt_open=!strcmp(mode,"bt-open-error");
    if(!strcmp(mode,"bt-before") || !strcmp(mode,"bt-loss") || fail_bt_open)
        bt_output_publish("F0:D3:1F:3D:29:F7");
    fail_write=!strcmp(mode,"pcm-error"); fail_cleanup=!strcmp(mode,"cleanup-error");
    web_linux_t w; web_linux_init(&w);
    if(raw_case) { expect_silence=true; atomic_store(&w.muted,true); }
    assert(raw_case?web_linux_start_pcm(&w,raw_pipe[0],true):web_linux_start(&w,argv[1]));
    uint32_t start=clock_ms(),cancel_at=0;
    bool cancelled=false,heard=false,buffered=false;
    bool lost=false,returned=false,saw_bt_error=false;
    uint32_t first_listening=0;
    while(w.running && clock_ms()-start<WEB_STARTUP_MS+5000) {
        if(raw_case) {
            ssize_t n=write(raw_pipe[1],raw_samples,sizeof(raw_samples));
            if(n>0) raw_bytes+=(unsigned)n;
            else assert(errno==EAGAIN || errno==EINTR);
            if(clock_ms()-start>4800 && clock_ms()-start<5500) {
                atomic_store(&w.output,1); bt_output_publish("F0:D3:1F:3D:29:F7");
            }
            if(clock_ms()-start>=5500) bt_output_publish(NULL);
        }
        int phase=atomic_load(&w.phase);
        if(phase==WEB_LISTENING) {
            heard=true;
            if(!first_listening) first_listening=clock_ms();
        }
        if(!strcmp(mode,"slow-play") && first_listening && !cancelled) assert(phase==WEB_LISTENING);
        if(phase==WEB_BUFFERING) buffered=true;
        if(bt_output_state()==AUDIO_OUTPUT_BT_ERROR) saw_bt_error=true;
        if(!strcmp(mode,"bt-switch") && writes>5 && !atomic_load(&bt_link))
            bt_output_publish("F0:D3:1F:3D:29:F7");
        if(!strcmp(mode,"bt-ramp") && levels[BOARD_AMP_POWER] && !atomic_load(&bt_link))
            bt_output_publish("F0:D3:1F:3D:29:F7");
        if(!strcmp(mode,"bt-loss") && bt_writes>5 && !lost) {
            bt_output_publish(NULL); lost=true;
        }
        if(!strcmp(mode,"bt-loss") && lost && !returned && writes>2) {
            bt_output_publish("F0:D3:1F:3D:29:F7"); returned=true;
        }
        bool stop=atomic_load(&eq_done) || (!strcmp(mode,"slow-play") && first_listening && clock_ms()-first_listening>=4000) ||
            (raw_case && clock_ms()-start>6500) ||(!strcmp(mode,"stop-connect") && clock_ms()-start>100) ||
            (!strcmp(mode,"stop-buffer") && phase==WEB_BUFFERING) ||
            ((!strcmp(mode,"stop-play") || fail_cleanup) && phase==WEB_LISTENING) ||
            (fail_bt_open && saw_bt_error) ||
            (bt_case && !fail_bt_open && (strcmp(mode,"bt-loss")?bt_writes>12:returned && bt_opens>=2 && bt_writes>12));
        if(stop && !cancelled) { cancel_at=clock_ms(); cancelled=true; web_linux_stop(&w); }
        (void)web_linux_poll(&w);
        const struct timespec t={0,1000000}; nanosleep(&t,NULL);
    }
    assert(!w.running); assert(!opened);
    if(cancelled) { printf("WEB_STOP elapsed_ms=%u\n",clock_ms()-cancel_at); assert(clock_ms()-cancel_at<3500); }
    if(fail_cleanup) assert(!w.safe); else assert(w.safe && !levels[BOARD_AMP_POWER]);
    assert(!levels[BOARD_AMP_UNMUTE] && levels[BOARD_AMP_FAULT]);
    if(!strcmp(mode,"stop-connect") || !strcmp(mode,"stop-buffer")) assert(!unmutes && !writes);
    if(!strcmp(mode,"stop-buffer")) assert(buffered);
    if(!strcmp(mode,"stop-play") || !strcmp(mode,"slow-play")) assert(heard && writes);
    if(!strcmp(mode,"network-loss")) assert(heard && buffered && w.failed);
    if(fail_bt_open) assert(saw_bt_error && !unmutes && !writes && !bt_writes);
    if(bt_case && !fail_bt_open) {
        assert(bt_opens>=1 && bt_writes>12 && bt_closes==bt_opens);
        if(!strcmp(mode,"bt-before")) assert(!unmutes && !writes);
        if(!strcmp(mode,"bt-ramp")) assert(!unmutes && !writes);
        if(!strcmp(mode,"bt-switch")) assert(writes>5 && !opened);
        if(!strcmp(mode,"bt-loss")) assert(lost && returned && bt_opens>=2 && unmutes && writes);
    }
    if(eq_case) {
        assert(atomic_load(&eq_done) && heard && !w.failed && energy[0]>0);
        const double expected[]={0,2.99,-5.18,0};
        for(unsigned i=0;i<4;i++) {
            double db=10*log10(energy[i]/energy[0]);
            printf("WEB_EQ_80HZ phase=%u db=%.3f\n",i,db);
            assert(fabs(db-expected[i])<0.3);
        }
    }
    if(!cancelled) assert(w.failed);
    if(raw_case) {
        assert(heard && writes && bt_writes && bt_closes==bt_opens);
        assert(raw_bytes>192000 && raw_bytes<192000*4);
        assert(!w.failed && w.raw_fd==-1);
        close(raw_pipe[0]); close(raw_pipe[1]);
        printf("BROWSER_PCM_TEST bytes=%llu output_switch=1 safe=1\n",(unsigned long long)raw_bytes);
    }
    puts("WEB_WORKER_TEST_OK"); return 0;
}
