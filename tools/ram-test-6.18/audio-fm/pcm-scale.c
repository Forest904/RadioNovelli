/* RAM-only speaker diagnostic: stepped tone scale on one PCM channel. */
#include <tinyalsa/asoundlib.h>
#include <math.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <time.h>

static const unsigned int tones[] = {220, 330, 440, 660, 880, 1320, 1760};

int main(int argc, char **argv)
{
    if (argc != 2 || (strcmp(argv[1], "left") && strcmp(argv[1], "right"))) {
        fprintf(stderr, "usage: pcm-scale left|right\n");
        return 2;
    }
    const unsigned int active = !strcmp(argv[1], "right");
    struct pcm_config cfg = {
        .channels=2, .rate=48000, .period_size=1024, .period_count=2,
        .format=PCM_FORMAT_S16_LE, .start_threshold=1024,
        .stop_threshold=2048, .silence_threshold=0
    };
    int16_t buf[2048];
    struct timespec start, end;
    struct pcm *p = pcm_open(0, 0, PCM_OUT, &cfg);
    if (!p || !pcm_is_ready(p)) {
        fprintf(stderr, "PCM open failed: %s\n", p ? pcm_get_error(p) : "allocation");
        if (p) pcm_close(p);
        return 1;
    }
    clock_gettime(CLOCK_MONOTONIC, &start);
    unsigned int frames = 0, nonzero = 0;
    for (unsigned int tone = 0; tone < sizeof(tones)/sizeof(tones[0]); tone++) {
        printf("channel=%s tone=%uHz\n", argv[1], tones[tone]);
        fflush(stdout);
        /* 0.70 s tone at -20 dBFS, then 0.20 s silence. */
        const unsigned int sounding = 33600, total = 43200, ramp = 2400;
        for (unsigned int base = 0; base < total; base += 1024) {
            unsigned int count = total - base;
            if (count > 1024) count = 1024;
            for (unsigned int i = 0; i < count; i++) {
                unsigned int t = base + i;
                double envelope = t < ramp ? t/(double)ramp :
                    t >= sounding ? 0.0 :
                    t > sounding-ramp ? (sounding-t)/(double)ramp : 1.0;
                int16_t value = (int16_t)(3276.7 * envelope *
                    sin(2.0 * 3.141592653589793 * tones[tone] * t / 48000.0));
                buf[2*i] = active == 0 ? value : 0;
                buf[2*i+1] = active == 1 ? value : 0;
                if (value) nonzero++;
            }
            int ret = pcm_writei(p, buf, count);
            if (ret != (int)count) {
                fprintf(stderr, "write frames=%u returned=%d: %s\n",
                        count, ret, pcm_get_error(p));
                pcm_close(p);
                return 3;
            }
            frames += count;
        }
    }
    /* One buffer of silence lets the final ramp drain before close. */
    memset(buf, 0, sizeof(buf));
    if (pcm_writei(p, buf, 1024) != 1024) {
        fprintf(stderr, "final flush failed: %s\n", pcm_get_error(p));
        pcm_close(p);
        return 4;
    }
    frames += 1024;
    clock_gettime(CLOCK_MONOTONIC, &end);
    double seconds = end.tv_sec-start.tv_sec+(end.tv_nsec-start.tv_nsec)/1e9;
    printf("channel=%s frames=%u nonzero=%u elapsed=%.3f s\n",
           argv[1], frames, nonzero, seconds);
    pcm_close(p);
    return seconds > 6.20 && seconds < 6.80 && nonzero > 190000 ? 0 : 5;
}
