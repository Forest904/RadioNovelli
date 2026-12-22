#include "src/services/media/pcm_equalizer.h"
#include <math.h>
#include <stdlib.h>
#include <string.h>

/* Two bounded stereo cascades, owned by a single playback worker. */
typedef struct {
    double b0,b1,b2,a2,z1[2],z2[2];
} section_t;
typedef struct {
    section_t band[EQ_BANDS];
    unsigned count;
    eq_curve_t curve;
    double scale;
} bank_t;
struct pcm_equalizer {
    unsigned rate,remaining;
    pcm_level_t level;
    bank_t active,next;
};

void pcm_equalizer_close(pcm_equalizer_t **owner)
{
    free(*owner);
    *owner=NULL;
}

static const unsigned centers[EQ_BANDS]={80,250,1000,4000,10000};

/* Each peaking filter is monotone from its center to either endpoint.
 * Sum per-band upper bounds over small intervals to account for actual
 * overlap without charging the full boost of every separated band. */
static double headroom(unsigned rate,eq_curve_t curve)
{
    const double pi=3.14159265358979323846;
    double center[EQ_BANDS],gain[EQ_BANDS],alpha[EQ_BANDS];
    for(unsigned i=0;i<EQ_BANDS;++i) {
        double w=2*pi*centers[i]/rate;
        center[i]=cos(w);
        gain[i]=pow(10,curve.db[i]/40.0);
        alpha[i]=sin(w)*sinh(log(2.0)*w/(2*sin(w)));
    }
    double peak=0,previous=1;
    for(unsigned bin=1;bin<=1024;++bin) {
        double fraction=(double)bin/1024;
        double edge=cos(pi*fraction*fraction);
        double upper=0;
        for(unsigned i=0;i<EQ_BANDS;++i) {
            if(!curve.db[i]) continue;
            if(curve.db[i]>0 && center[i]>=edge && center[i]<=previous) {
                upper+=curve.db[i];
                continue;
            }
            double x0=previous-center[i],x1=edge-center[i];
            double y0=alpha[i]*sqrt(fmax(0,1-previous*previous)),
                y1=alpha[i]*sqrt(fmax(0,1-edge*edge));
            double a=gain[i]*gain[i];
            double h0=(x0*x0+a*y0*y0)/(x0*x0+y0*y0/a);
            double h1=(x1*x1+a*y1*y1)/(x1*x1+y1*y1/a);
            upper+=10*log10(fmax(h0,h1));
        }
        peak=fmax(peak,upper);
        previous=edge;
    }
    return peak;
}

static bank_t prepare(unsigned rate,pcm_level_t level,eq_curve_t curve)
{
    bank_t bank={.curve=curve,.scale=1};
    for(unsigned i=0;i<EQ_BANDS;i++) {
        if(!curve.db[i]) continue;
        double w=6.283185307179586*centers[i]/rate;
        double a=pow(10,curve.db[i]/40.);
        double alpha=sin(w)*sinh(log(2.)*w/(2*sin(w)));
        double d=1+alpha/a;
        bank.band[bank.count++]=(section_t){
            .b0=(1+alpha*a)/d,.b1=-2*cos(w)/d,
            .b2=(1-alpha*a)/d,.a2=(1-alpha/a)/d
        };
    }
    /* Spend at most half the decoder attenuation on EQ. Keep the rest
     * for codec overshoot, resampling and non-sinusoidal peaks. */
    double allowance=level==PCM_HALF?3.:level==PCM_QUARTER?6.:0.;
    if(bank.count) bank.scale=pow(10,-fmax(0,headroom(rate,curve)-allowance)/20);
    return bank;
}

/* Transposed direct form II. The numerator and denominator share b1. */
static double process(bank_t *bank,unsigned ch,double input)
{
    double x=input*bank->scale;
    for(unsigned i=0;i<bank->count;i++) {
        section_t *s=&bank->band[i];
        double y=s->b0*x+s->z1[ch];
        s->z1[ch]=s->b1*(x-y)+s->z2[ch];
        s->z2[ch]=s->b2*x-s->a2*y;
        x=y;
    }
    return x;
}

bool pcm_equalizer_settled(const pcm_equalizer_t *eq,eq_curve_t curve)
{
    return eq && !eq->remaining && !memcmp(&eq->active.curve,&curve,sizeof(curve));
}

bool pcm_equalizer_input(pcm_equalizer_t **owner,unsigned rate,pcm_level_t level,eq_curve_t curve,
                           void *samples,unsigned frames)
{
    if((unsigned)level>PCM_QUARTER || !owner || !samples || !frames || frames>8192 || (rate!=44100 && rate!=48000)) return false;
    for(unsigned i=0;i<EQ_BANDS;++i)
        if(curve.db[i]<-EQ_GAIN_LIMIT_DB || curve.db[i]>EQ_GAIN_LIMIT_DB) return false;
    if(!*owner) {
        *owner=calloc(1,sizeof(**owner));
        if(!*owner) return false;
    }
    pcm_equalizer_t *eq=*owner;
    unsigned duration=rate*30/1000;
    if(eq->rate!=rate || eq->level!=level) {
        eq->level=level;
        eq->rate=rate;
        eq->remaining=0;
        eq->active=prepare(rate,level,curve);
    }
    /* Finish the current fade before sampling the latest slider value. */
    unsigned char *data=samples;
    unsigned check_at=eq->remaining;
    for(unsigned i=0;i<frames;i++) {
        if(i==check_at) {
            if(!pcm_equalizer_settled(eq,curve)) {
                eq->next=prepare(rate,level,curve);
                eq->remaining=duration;
                check_at=i+duration;
            } else if(!eq->active.count) return true;
        }
        for(unsigned ch=0;ch<2;ch++) {
            int16_t sample;
            memcpy(&sample,data,sizeof(sample));
            double y=process(&eq->active,ch,sample);
            if(eq->remaining) {
                double mix=(double)(duration+1-eq->remaining)/duration;
                y+=mix*(process(&eq->next,ch,sample)-y);
            }
            sample=(int16_t)lrint(fmin(32767,fmax(-32768,y)));
            memcpy(data,&sample,sizeof(sample));
            data+=sizeof(sample);
        }
        if(eq->remaining && !--eq->remaining) eq->active=eq->next;
    }
    return true;
}

bool pcm_equalizer_process(pcm_equalizer_t **owner,unsigned rate,eq_curve_t curve,
                           void *samples,unsigned frames)
{
    return pcm_equalizer_input(owner,rate,PCM_UNSCALED,curve,samples,frames);
}
