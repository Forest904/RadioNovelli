#include "src/core/audio/presets.h"
#include "src/services/media/pcm_equalizer.h"
#include <assert.h>
#include <complex.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>

static const double tau=6.283185307179586;
static const unsigned centers[]={80,250,1000,4000,10000};

/* Independent reference: evaluate the complex RBJ transfer polynomial. */
static double reference(unsigned rate,eq_curve_t curve,double hz)
{
    double complex z=cexp(-I*tau*hz/rate),h=1;
    for(unsigned b=0;b<EQ_BANDS;b++) {
        if(!curve.db[b]) continue;
        double w=tau*centers[b]/rate,a=pow(10,curve.db[b]/40.);
        double alpha=sin(w)*sinh(log(2)*w/(2*sin(w)));
        double complex base=1-2*cos(w)*z+z*z, delta=alpha*(1-z*z);
        h*=(base+a*delta)/(base-delta/a);
    }
    return 20*log10(cabs(h));
}

static void measure(unsigned rate,unsigned id,pcm_level_t level)
{
    eq_curve_t curve=eq_factory(id)->curve;
    double margin=0;
    for(unsigned i=0;i<=rate/2;i++) margin=fmax(margin,reference(rate,curve,i));
    margin=fmax(0,margin-3*level);
    double amplitude=20000./(1u<<level);
    pcm_equalizer_t *eq=NULL;
    for(unsigned k=0;k<66;k++) {
        unsigned hz=k<5?centers[k]:(unsigned)round(20*pow(1000,(k-5)/60.));
        double in=0,out=0,cs=0,sn=0;
        int peak=0;
        /* 100 ms settling followed by a coherent one-second window. */
        for(unsigned n=0;n<rate+rate/10;) {
            int16_t samples[1024]={0};
            unsigned len=rate+rate/10-n;
            if(len>512) len=512;
            for(unsigned j=0;j<len;j++)
                samples[2*j+(k%2)]=(int16_t)round(amplitude*sin(tau*hz*(n+j)/rate));
            assert(pcm_equalizer_input(&eq,rate,level,curve,samples,len));
            for(unsigned j=0;j<len;j++,n++) {
                assert(!samples[2*j+1-k%2] || n<rate/10);
                if(n<rate/10) continue;
                double t=tau*hz*n/rate,x=round(amplitude*sin(t)),y=samples[2*j+k%2];
                if(abs((int)y)>peak) peak=abs((int)y);
                in+=x*x; out+=y*y; cs+=y*cos(t); sn+=y*sin(t);
            }
        }
        double level=10*log10(out/in),target=reference(rate,curve,hz)-margin;
        double residual=fmax(1e-14,1-2*(cs*cs+sn*sn)/(rate*out));
        printf("%u,%u,%u,%.5f,%.5f,%.5f,%.5f,%d,%.3f\n",rate,id,hz,level,target,
               margin,sqrt(out/rate),peak,10*log10(residual));
        assert(peak<32767 && fabs(level-target)<0.3 && residual<1e-6);
    }
    pcm_equalizer_close(&eq);
}

int main(int argc,char **argv)
{
    pcm_level_t level=argc==1?PCM_UNSCALED:(pcm_level_t)atoi(argv[1]);
    puts("rate,id,hz,db,target_db,headroom_db,rms,peak,thdn_db");
    for(unsigned rate=44100;rate<=48000;rate+=3900)
        for(unsigned i=0;i<EQ_CUSTOM;i++) measure(rate,i,level);
    return 0;
}
