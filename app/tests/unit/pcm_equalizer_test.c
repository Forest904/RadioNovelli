#include "src/services/media/pcm_equalizer.h"
#include <assert.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static double response(unsigned rate,unsigned hz,eq_curve_t curve)
{
    pcm_equalizer_t *filter=NULL;
    int16_t samples[1024],original[1024];
    double input=0,output=0;
    for(unsigned block=0;block<64;++block) {
        for(unsigned i=0;i<512;++i) {
            samples[2*i]=(int16_t)(32000*sin(6.283185307179586*hz*(block*512+i)/rate));
            samples[2*i+1]=0;
        }
        memcpy(original,samples,sizeof(samples));
        assert(pcm_equalizer_process(&filter,rate,curve,samples,512));
        if(!filter) assert(!memcmp(original,samples,sizeof(samples)));
        for(unsigned i=0;i<512;++i) {
            assert(samples[2*i+1]==0);
            assert(abs((int)samples[2*i])<32767);
            if(block>=32) {
                input+=(double)original[2*i]*original[2*i];
                output+=(double)samples[2*i]*samples[2*i];
            }
        }
    }
    pcm_equalizer_close(&filter);
    return 10*log10(output/input);
}

int main(void)
{
    unsigned centers[]={80,250,1000,4000,10000};
    for(unsigned rate=44100;rate<=48000;rate+=3900) {
        eq_curve_t curve={0};
        assert(response(rate,1000,curve)==0);
        for(unsigned i=0;i<EQ_BANDS;++i) {
            curve.db[i]=-EQ_GAIN_LIMIT_DB;
            assert(fabs(response(rate,centers[i],curve)+EQ_GAIN_LIMIT_DB)<0.1);
            curve.db[i]=EQ_GAIN_LIMIT_DB;
            assert(fabs(response(rate,centers[i],curve))<0.1);
            curve.db[i]=0;
        }
        memset(curve.db,EQ_GAIN_LIMIT_DB,sizeof(curve.db));
        assert(response(rate,1000,curve)<0);
        const double outside_bands=response(rate,25,curve);
        assert(outside_bands>-13 && outside_bands<-6);
        assert(response(rate,1000,curve)>outside_bands+5);
    }
    puts("PASS stereo bypass, five band centers and static headroom at 44100/48000 Hz");
}
