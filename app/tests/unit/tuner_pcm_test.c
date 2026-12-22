#include "src/platform/tuner/tuner_pcm.h"
#include "src/platform/audio/eq_settings.h"
#include "src/services/media/music_clip.h"
#include <tinyalsa/asoundlib.h>
#include <assert.h>
#include <errno.h>
#include <string.h>

struct pcm { bool open; };
static struct pcm capture,playback;
static bool direct,adc,read_error;
static unsigned read_count,write_count;
static bool linked;
static unsigned bt_writes,bt_closes;
static bool hold_child;
bool bt_output_target(char address[18])
{
    if(linked) memcpy(address,"F0:D3:1F:3D:29:F7",18);
    else address[0]=0;
    return linked;
}
bool bt_output_open(bt_output_t *b,const char address[18],unsigned rate)
{
    assert(linked && rate==48000 && !strcmp(address,"F0:D3:1F:3D:29:F7"));
    b->fd=7; b->pid=42;
    return true;
}
int bt_output_write(bt_output_t *b,const int16_t *data,unsigned frames,unsigned volume,bool muted)
{
    assert(b->fd==7 && data && frames<=1152 && volume<=100 && !muted);
    ++bt_writes;
    return (int)frames;
}
bool bt_output_close(bt_output_t *b)
{
    assert(b->pid==42);
    b->fd=-1;
    if(hold_child) return false;
    b->pid=0; ++bt_closes;
    return true;
}
struct pcm *pcm_open(unsigned card,unsigned dev,unsigned flags,const struct pcm_config *config)
{
    assert(!card && !dev && config->rate==48000 && config->channels==2);
    assert(flags & PCM_NONBLOCK);
    struct pcm *p=(flags & PCM_IN)?&capture:&playback;
    assert(!p->open);
    p->open=true;
    return p;
}
int pcm_is_ready(const struct pcm *p) { return p->open; }
int pcm_close(struct pcm *p) { assert(p->open); p->open=false; return 0; }
bool fm_mixer_route(fm_mixer_t *m,bool enable) { (void)m; direct=enable; return true; }
bool fm_mixer_pcm(fm_mixer_t *m,bool enable) { (void)m; assert(!direct); adc=enable; return true; }
bool fm_mixer_capture(fm_mixer_t *m,bool enable) { (void)m; assert(direct); adc=enable; return true; }
int pcm_readi(struct pcm *p,void *data,unsigned frames)
{
    assert(p==&capture && p->open && adc);
    if(read_error) { errno=EIO; return -1; }
    memset(data,0,4*frames);
    ((int16_t *)data)[0]=12000;
    ++read_count;
    return (int)frames;
}
int pcm_writei(struct pcm *p,const void *data,unsigned frames)
{
    assert(p==&playback && p->open && !direct);
    if(!write_count) {
        assert(((const int16_t *)data)[0]!=12000);
        ++write_count;
        return 12;
    }
    ++write_count;
    return (int)frames;
}
bool fm_mixer_headphones(fm_mixer_t *m,bool enabled,bool analog) { (void)m;(void)enabled;(void)analog; return true; }
bool fm_mixer_local_volume(fm_mixer_t *m,output_endpoint_t o,unsigned v,bool muted) { (void)m;(void)o;(void)v;(void)muted;return true; }
int main(void)
{
    eq_preferences_t routes={.route=3};
    eq_settings_publish(routes);
    assert(output_requested(false)==OUTPUT_EXTERNAL);
    assert(output_requested(true)==OUTPUT_BLUETOOTH);
    output_sensed_jack(true);
    assert(output_requested(true)==OUTPUT_JACK && output_requested(false)==OUTPUT_JACK);
    output_sensed_jack(false);
    assert(output_requested(true)==OUTPUT_BLUETOOTH && output_requested(false)==OUTPUT_EXTERNAL);
    output_manual_jack(true);
    assert(output_requested(true)==OUTPUT_JACK);
    routes.route=0;
    eq_settings_publish(routes);
    output_manual_jack(false);
    assert(output_requested(false)==OUTPUT_INTERNAL);
    fm_linux_t fm={0};
    tuner_pcm_t stream={0};
    tuner_pcm_bind(&stream,&fm);
    assert(fm.pcm_route(&stream,&fm.mixer) && direct && !capture.open);
    fm.sequence.status=FM_SEQUENCE_PLAYING;
    assert(fm.pcm_step(&stream) && !capture.open);
    assert(music_clip_begin(RADIO_FM));
    assert(fm.pcm_step(&stream) && capture.open && adc && direct && !playback.open);
    music_clip_cancel();
    assert(fm.pcm_step(&stream) && !capture.open && !adc && direct);
    fm.dab_mode=true;
    assert(music_clip_begin(RADIO_DAB));
    assert(fm.pcm_step(&stream) && capture.open && adc && direct);
    assert(fm.pcm_close(&stream,&fm.mixer) && !capture.open && !adc && direct);
    music_clip_cancel();
    read_count=0;
    eq_preferences_t settings={0};
    settings.curve[EQ_INTERNAL].db[2]=-6;
    eq_settings_publish(settings);
    assert(fm.pcm_route(&stream,&fm.mixer) && !direct && adc);
    assert(fm.pcm_step(&stream) && stream.pending==1012);
    assert(eq_settings_state()==EQ_RUNNING);
    assert(fm.pcm_step(&stream) && !stream.pending && read_count==1);
    read_error=true;
    assert(!fm.pcm_step(&stream));
    assert(fm.pcm_close(&stream,&fm.mixer));
    assert(!capture.open && !playback.open && !adc && !stream.session.filter);
    assert(fm.pcm_close(&stream,&fm.mixer));
    linked=true;
    read_error=false;
    assert(fm.desired_output(false)==OUTPUT_BLUETOOTH);
    fm.endpoint=OUTPUT_BLUETOOTH;
    fm.volume=60;
    assert(fm.pcm_route(&stream,&fm.mixer) && capture.open && !playback.open && adc && !direct);
    assert(fm.output_volume(&fm.mixer,OUTPUT_BLUETOOTH,60,false) && !direct);
    assert(fm.pcm_step(&stream) && bt_writes==1);
    hold_child=true;
    assert(!fm.pcm_close(&stream,&fm.mixer) && stream.session.output.pid==42 && stream.session.output.fd==-1);
    assert(!fm.pcm_route(&stream,&fm.mixer));
    hold_child=false;
    assert(fm.pcm_close(&stream,&fm.mixer) && bt_closes==1 && !capture.open && !adc);
    linked=false;
    assert(fm.desired_output(false)==OUTPUT_INTERNAL);
}
