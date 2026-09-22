/* RAM-only diagnostic: explicit nonzero PCM, exact frame count and timing. */
#include <tinyalsa/asoundlib.h>
#include <stdint.h>
#include <stdio.h>
#include <math.h>
#include <time.h>

int main(void)
{
    struct pcm_config cfg = {
        .channels=2, .rate=48000, .period_size=1024, .period_count=2,
        .format=PCM_FORMAT_S16_LE, .start_threshold=1024,
        .stop_threshold=2048, .silence_threshold=0
    };
    int16_t buf[2048];
    unsigned int frames=0, nonzero=0;
    struct timespec start, end;
    struct pcm *p=pcm_open(0,0,PCM_OUT,&cfg);
    if (!p || !pcm_is_ready(p)) {
        fprintf(stderr,"PCM open failed: %s\n",p?pcm_get_error(p):"allocation");
        if(p) pcm_close(p);
        return 1;
    }
    clock_gettime(CLOCK_MONOTONIC,&start);
    /* Three seconds of 440 Hz at -20 dBFS, followed by silence to flush. */
    while(frames<148800) {
        unsigned int n=148800-frames;
        if(n>1024) n=1024;
        for(unsigned int i=0;i<n;i++) {
            unsigned int t=frames+i;
            double ramp=t<2400?t/2400.0:t>141600?(144000.0-t)/2400.0:1.0;
            int16_t v=t>=144000?0:(int16_t)(3276.7*ramp*sin(2*3.141592653589793*440*t/48000));
            buf[2*i]=buf[2*i+1]=v;
            if(v) nonzero++;
        }
        int ret=pcm_writei(p,buf,n);
        if(ret!=(int)n) {
            fprintf(stderr,"write frames=%u returned=%d: %s\n",n,ret,pcm_get_error(p));
            pcm_close(p); return 2;
        }
        frames+=n;
    }
    clock_gettime(CLOCK_MONOTONIC,&end);
    double seconds=end.tv_sec-start.tv_sec+(end.tv_nsec-start.tv_nsec)/1e9;
    printf("frames=%u nonzero_frames=%u elapsed=%.3f s\n",frames,nonzero,seconds);
    pcm_close(p);
    return seconds>2.9 && seconds<3.5 && nonzero>140000?0:3;
}
