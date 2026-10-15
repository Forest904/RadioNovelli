#include "platform/fm_mixer.h"
#include <tinyalsa/mixer.h>
#include <stdio.h>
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
    {"MIC Bias Switch",1,{1,0}}
};
static int writes,fail_at,wrong_read;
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
    CHECK(id<ctl->count && value>=0 && value<=(ctl==controls?16:1));
    if(++writes==fail_at) return -1;
    ctl->values[id]=value; return 0;
}
int main(void)
{
    fm_mixer_t mixer={0}; CHECK(fm_mixer_open(&mixer));
    for(unsigned percent=0;percent<=100;++percent) {
        CHECK(fm_mixer_volume(&mixer,percent,false));
        CHECK(controls[0].values[0]==controls[0].values[1]);
    }
    CHECK(controls[0].values[0]==16);
    CHECK(fm_mixer_volume(&mixer,33,false) && controls[0].values[0]==5 &&
          controls[0].values[1]==5); /* Default UI near one third of the allowed raw 16. */
    int before=writes; CHECK(!fm_mixer_volume(&mixer,101,false) && writes==before);
    CHECK(fm_mixer_volume(&mixer,100,true) && controls[0].values[0]==0);
    CHECK(fm_mixer_route(&mixer,true));
    CHECK(controls[6].values[0]==0);
    CHECK(controls[1].values[0]==1 && controls[4].values[0]==1 && controls[5].values[0]==1);
    fail_at=writes+1; before=writes;
    CHECK(!fm_mixer_route(&mixer,false));
    CHECK(writes-before==9); /* Cleanup continues after first failed write. */
    CHECK(controls[1].values[0]==0 && controls[4].values[0]==0 && controls[5].values[0]==0);
    wrong_read=1; CHECK(!fm_mixer_volume(&mixer,25,false)); wrong_read=0;
    fail_at=writes+1; before=writes;
    CHECK(!fm_mixer_route(&mixer,true) && writes-before==9);
    CHECK(controls[1].values[0]==0); /* Failed safe baseline prevents enable. */
    fm_mixer_close(&mixer); CHECK(!device.active && !mixer.handle);
    CHECK(!fm_mixer_volume(&mixer,25,false));
    puts("PASS mixer: qualified range, mute, readback, cleanup continuation and enable guard");
    return 0;
}
