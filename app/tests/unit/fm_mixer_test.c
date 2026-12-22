#include "src/platform/tuner/fm_mixer.h"
#include <tinyalsa/mixer.h>
#include <stdio.h>
#include <math.h>
#include <stdlib.h>
#include <string.h>
struct mixer { int active; };
struct mixer_ctl { const char *name; unsigned count; int values[2]; };
static struct mixer device;
static struct mixer_ctl controls[]={
    {"Speaker Volume",2,{0,0}}, {"Speaker Switch",2,{0,0}},
    {"Left SPK Mixer Left DAC Switch",1,{0,0}},
    {"Right SPK Mixer Right DAC Switch",1,{0,0}},
    {"Left SPK Mixer INB1 Switch",1,{0,0}},
    {"Right SPK Mixer INB2 Switch",1,{0,0}},
    {"MIC Bias Switch",1,{1,0}}, {"Headphone Volume",2,{0,0}}, {"Headphone Switch",2,{0,0}},
    {"Left HP Mixer Right DAC Switch",1,{0}}, {"Right HP Mixer Left DAC Switch",1,{0}},
    {"Left HP Mixer INB2 Switch",1,{0}}, {"Right HP Mixer INB1 Switch",1,{0}},
    {"Left HP Output Mixer Switch",1,{0}}, {"Right HP Output Mixer Switch",1,{0}}
};
static int writes,fail_at,wrong_read;
static int last_gain_write,first_enable;
#define CHECK(x) do { if(!(x)) { fprintf(stderr,"mixer failure line %d\n",__LINE__); exit(1); } } while(0)
struct mixer *mixer_open(unsigned card) { CHECK(card==0); device.active=1; return &device; }
void mixer_close(struct mixer *m) { CHECK(m==&device); device.active=0; }
struct mixer_ctl *mixer_get_ctl_by_name(struct mixer *m,const char *name)
{
    CHECK(m==&device && device.active);
    for(unsigned i=0;i<sizeof(controls)/sizeof(*controls);++i) if(!strcmp(name,controls[i].name)) return &controls[i];
    return NULL;
}
unsigned mixer_ctl_get_num_values(const struct mixer_ctl *ctl) { return ctl->count; }
int mixer_ctl_get_value(const struct mixer_ctl *ctl,unsigned id)
{ CHECK(id<ctl->count); return wrong_read?-1:ctl->values[id]; }
int mixer_ctl_set_value(struct mixer_ctl *ctl,unsigned id,int value)
{
    CHECK(id<ctl->count && value>=0 && value<=(ctl==controls || ctl==&controls[7]?16:1));
    if(++writes==fail_at) return -1;
    if(ctl==controls || ctl==&controls[7]) last_gain_write=writes;
    if((ctl==&controls[1] || ctl==&controls[8]) && value && !first_enable) first_enable=writes;
    ctl->values[id]=value; return 0;
}
int main(void)
{
    fm_mixer_t mixer={0}; CHECK(fm_mixer_open(&mixer));
    const int db[]={-62,-58,-54,-50,-46,-42,-38,-35,-32,-29,-26,-23,-20,-17,-14,-12,-10};
    for(output_endpoint_t ep=OUTPUT_INTERNAL;ep<=OUTPUT_JACK;++ep) {
        int cap=ep==OUTPUT_INTERNAL?16:ep==OUTPUT_EXTERNAL?12:15;
        struct mixer_ctl *gain=ep==OUTPUT_JACK?&controls[7]:&controls[0];
        struct mixer_ctl *gate=ep==OUTPUT_JACK?&controls[8]:&controls[1];
        struct mixer_ctl *inactive=ep==OUTPUT_JACK?&controls[1]:&controls[8];
        inactive->values[0]=inactive->values[1]=1; /* Stale state from the previous route. */
        int previous=0;
        for(unsigned percent=1;percent<=100;++percent) {
            first_enable=0;
            CHECK(fm_mixer_local_volume(&mixer,ep,percent,false));
            CHECK(first_enable>last_gain_write);
            CHECK(!inactive->values[0] && !inactive->values[1]);
            int raw=gain->values[0];
            CHECK(raw>=previous && raw<=cap && raw==gain->values[1]);
            CHECK(gate->values[0]==1 && gate->values[1]==1);
            double target=db[cap]+20*log10(percent/100.0);
            for(int i=0;i<=cap;++i) CHECK(fabs(db[raw]-target)<=fabs(db[i]-target));
            previous=raw;
        }
        CHECK(previous==cap);
        for(unsigned mute=0;mute<2;++mute) {
            inactive->values[0]=inactive->values[1]=1;
            CHECK(fm_mixer_local_volume(&mixer,ep,mute?50:0,mute));
            CHECK(!inactive->values[0] && !inactive->values[1]);
            CHECK(!gate->values[0] && !gate->values[1]);
        }
        fail_at=writes+6; /* Right channel enable fails after left opens. */
        CHECK(!fm_mixer_local_volume(&mixer,ep,50,false));
        CHECK(!gate->values[0] && !gate->values[1]);
        CHECK(fm_mixer_local_volume(&mixer,ep,50,false));
    }
    first_enable=0;
    CHECK(fm_mixer_headphones(&mixer,true,true) && !first_enable);
    CHECK(fm_mixer_headphones(&mixer,true,false) && !first_enable);
    CHECK(fm_mixer_headphones(&mixer,false,false) && !first_enable);
    int before=writes; CHECK(!fm_mixer_volume(&mixer,101,false) && writes==before);
    CHECK(fm_mixer_volume(&mixer,100,true) && controls[0].values[0]==0);
    CHECK(fm_mixer_route(&mixer,true));
    CHECK(controls[6].values[0]==0);
    CHECK(controls[1].values[0]==0 && controls[4].values[0]==1 && controls[5].values[0]==1);
    fail_at=writes+1; before=writes;
    CHECK(!fm_mixer_route(&mixer,false));
    CHECK(writes-before==11); /* Cleanup continues after first failed write. */
    CHECK(controls[1].values[0]==0 && controls[4].values[0]==0 && controls[5].values[0]==0);
    wrong_read=1; CHECK(!fm_mixer_volume(&mixer,25,false)); wrong_read=0;
    fail_at=writes+1; before=writes;
    CHECK(!fm_mixer_route(&mixer,true) && writes-before==11);
    CHECK(controls[1].values[0]==0); /* Failed safe baseline prevents enable. */
    fm_mixer_close(&mixer); CHECK(!device.active && !mixer.handle);
    CHECK(!fm_mixer_volume(&mixer,25,false));
    puts("PASS mixer: qualified range, mute, readback, cleanup continuation and enable guard");
    return 0;
}
