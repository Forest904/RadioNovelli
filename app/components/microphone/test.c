#define _GNU_SOURCE
#include "components/microphone/microphone.h"
#include <assert.h>
#include <fcntl.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <unistd.h>
static bool fail_cleanup;
static atomic_bool hold_writer,writer_entered;
void mic_test_writer_barrier(atomic_bool *cancel)
{
    if(!atomic_load(&hold_writer)) return;
    atomic_store(&writer_entered,true);
    while(!atomic_load(cancel)) { struct timespec t={0,1000000}; nanosleep(&t,NULL); }
    /* Cancel while a real WAV transaction is pending: finish its commit,
     * never abandon ownership because the caller requested shutdown. */
}
static unsigned played_source,played_boost,played_filter;
bool mic_hardware(bool playback,unsigned source,unsigned boost,unsigned filter,
    int16_t *samples,unsigned frames,atomic_bool *cancel,atomic_uint *volume,
    mic_progress_fn progress,void *context,bool *safe)
{
    (void)volume;
    if(playback) { played_source=source; played_boost=boost; played_filter=filter; }
    for(unsigned i=0;i<20 && !atomic_load(cancel);i++) { struct timespec t={0,1000000}; nanosleep(&t,NULL); }
    if(!playback) for(unsigned i=0;i<frames;i++) { samples[2*i]=(int16_t)(1000+2000*sin(i*.1)); samples[2*i+1]=(int16_t)(-2000+4000*sin(i*.2)); }
    mic_level_t levels[2]; mic_levels(samples,frames,levels); progress(context,10,levels);
    *safe=!fail_cleanup; return !fail_cleanup;
}
static mic_snapshot_t wait_done(mic_service_t *m)
{
    for(unsigned i=0;i<5000;i++) {
        mic_snapshot_t s=mic_snapshot(m); if(!s.busy) return s;
        struct timespec t={0,1000000}; nanosleep(&t,NULL);
    }
    assert(!"worker timeout"); return (mic_snapshot_t){0};
}
static bool wait_command(mic_service_t *m,mic_command_t command,unsigned source,
                         unsigned boost,unsigned filter,unsigned id)
{
    for(unsigned i=0;i<1000;i++) {
        if(mic_command(m,command,source,boost,filter,id)) return true;
        struct timespec pause={0,1000000}; nanosleep(&pause,NULL);
    }
    return false;
}
int main(void)
{
    char root[]="/tmp/radio-mic-test-XXXXXX"; assert(mkdtemp(root)); assert(!setenv("RADIO_MIC_TEST_ROOT",root,1));
    char path[384]; snprintf(path,sizeof(path),"%s/unit.wav",root);
    int16_t samples[]={-32768,32767,1000,-1000,0,0};
    assert(mic_wav_write(path,samples,3)); assert(!mic_wav_write(path,samples,3));
    mic_record_t r={0}; int16_t *copy=NULL;
    assert(mic_wav_read(path,&r,&copy) && r.frames==3 && !memcmp(copy,samples,sizeof(samples)));
    assert(r.levels[0].clipped==1 && r.levels[1].clipped==1); free(copy);
    int fd=open(path,O_WRONLY); assert(fd>=0 && pwrite(fd,"bad!",4,24)==4); close(fd);
    assert(!mic_wav_read(path,&r,NULL)); assert(!unlink(path));
    mic_service_t *m=mic_start(false); assert(m); assert(wait_done(m).count==0);
    assert(!mic_command(m,MIC_RECORD,4,0,0,0)); assert(!mic_command(m,MIC_RECORD,0,2,0,0));
    assert(wait_command(m,MIC_RECORD,2,1,0,0)); assert(!mic_command(m,MIC_RECORD,0,0,0,0));
    mic_snapshot_t s=wait_done(m); assert(s.count==1 && s.safe && s.state==MIC_IDLE);
    assert(s.records[0].source==2 && s.records[0].boost==1 && s.records[0].frames==MIC_RATE*MIC_SECONDS);
    assert(fabs(s.records[0].levels[0].dc-1000)<2 && fabs(s.records[0].levels[1].dc+2000)<2);
    assert(wait_command(m,MIC_PLAY,0,0,0,1)); assert(wait_done(m).state==MIC_IDLE);
    assert(played_source==2 && played_boost==1 && played_filter==0);
    assert(wait_command(m,MIC_RECORD,1,0,0,0)); mic_cancel(m); assert(wait_done(m).count==1);
    assert(mic_close(m));
    char writer_root[]="/tmp/radio-mic-writer-XXXXXX"; assert(mkdtemp(writer_root));
    assert(!setenv("RADIO_MIC_TEST_ROOT",writer_root,1));
    m=mic_start(false); wait_done(m);
    atomic_store(&hold_writer,true);
    assert(wait_command(m,MIC_RECORD,2,1,0,0));
    for(unsigned i=0;i<5000 && !atomic_load(&writer_entered);++i) {
        struct timespec t={0,1000000}; nanosleep(&t,NULL);
    }
    assert(atomic_load(&writer_entered) && mic_snapshot(m).busy);
    mic_observe_shutdown(m,false);
    mic_observe_shutdown(m,true);
    bool writer_reaped=false;
    assert(mic_close_observed(m,&writer_reaped) && writer_reaped);
    atomic_store(&hold_writer,false);
    m=mic_start(false); assert(wait_done(m).count==1); assert(mic_close(m));
    assert(!setenv("RADIO_MIC_TEST_ROOT",root,1));
    char faults[]="/tmp/radio-mic-faults-XXXXXX"; assert(mkdtemp(faults));
    assert(!setenv("RADIO_MIC_TEST_ROOT",faults,1));
    assert(!setenv("MIC_TEST_FAIL","rename",1));
    m=mic_start(false); wait_done(m);
    assert(wait_command(m,MIC_RECORD,2,1,0,0)); s=wait_done(m);
    assert(s.state==MIC_ERROR && s.count==0); assert(mic_close(m));
    snprintf(path,sizeof(path),"%s/m000001-s2-g1-f0.wav.tmp",faults);
    assert(access(path,F_OK)==0);
    unsetenv("MIC_TEST_FAIL");
    m=mic_start(false); wait_done(m);
    assert(wait_command(m,MIC_RECORD,2,1,0,0)); s=wait_done(m);
    assert(s.state==MIC_IDLE && s.records[0].id==2); assert(mic_close(m));
    assert(!setenv("MIC_TEST_FAIL","sync",1));
    m=mic_start(false); wait_done(m);
    assert(wait_command(m,MIC_RECORD,2,1,0,0)); s=wait_done(m);
    assert(s.state==MIC_ERROR); assert(mic_close(m));
    unsetenv("MIC_TEST_FAIL");
    m=mic_start(false); s=wait_done(m);
    assert(s.count==2 && s.records[1].id==3); assert(mic_close(m));
    /* An interrupted transaction reserves its ID, even after service restart.
     * Keep all evidence and skip the ID, regardless of capture parameters. */
    char interrupted[]="/tmp/radio-mic-interrupted-XXXXXX"; assert(mkdtemp(interrupted));
    assert(!setenv("RADIO_MIC_TEST_ROOT",interrupted,1));
    snprintf(path,sizeof(path),"%s/m000001-s2-g1-f0.wav.tmp",interrupted);
    FILE *partial=fopen(path,"w"); assert(partial); fputs("interrupted",partial); fclose(partial);
    m=mic_start(false); assert(wait_done(m).count==0); assert(mic_close(m));
    m=mic_start(false); assert(wait_done(m).count==0);
    assert(wait_command(m,MIC_RECORD,2,1,0,0)); s=wait_done(m);
    assert(s.state==MIC_IDLE && s.count==1 && s.records[0].id==2);
    assert(access(path,F_OK)==0); assert(mic_close(m));
    assert(!setenv("RADIO_MIC_TEST_ROOT",root,1));
    m=mic_start(false); s=wait_done(m); assert(s.count==1); /* Reopen the same archive. */
    snprintf(path,sizeof(path),"%s/%s",root,s.records[0].name); fd=open(path,O_WRONLY);
    assert(fd>=0 && pwrite(fd,"X",1,100)==1); close(fd);
    assert(wait_command(m,MIC_PLAY,0,0,0,1)); s=wait_done(m); assert(s.state==MIC_ERROR && s.count==0 && s.rejected==1);
    /* The snapshot can become idle before the previous worker is joinable. */
    assert(wait_command(m,MIC_RECORD,0,0,0,0));
    assert(wait_done(m).state==MIC_ERROR); /* No overwrite of corrupt evidence. */
    assert(mic_close(m));
    char clean[]="/tmp/radio-mic-safe-test-XXXXXX"; assert(mkdtemp(clean)); assert(!setenv("RADIO_MIC_TEST_ROOT",clean,1));
    m=mic_start(false); wait_done(m); fail_cleanup=true;
    assert(wait_command(m,MIC_RECORD,0,0,0,0)); s=wait_done(m); assert(!s.safe && s.count==0);
    bool reaped=false;
    assert(!mic_command(m,MIC_RECORD,0,0,0,0));
    assert(!mic_close_observed(m,&reaped) && reaped);
    printf("PASS synthetic offline only: WAV, DC/clip, archive/reopen, hash corruption, overlap, cancel, cleanup failure\n");
    return 0;
}
